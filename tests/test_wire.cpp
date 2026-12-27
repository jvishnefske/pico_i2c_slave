// The Wire wrapper (example_mem_wire/Wire.cpp) on its own: master-side
// buffering and result codes, slave-side receive, request and finish
// handling, over the simulated bus.
#include <array>
#include <cstdlib>
#include <string>
#include <vector>

#include "Wire.h"
#include "check.h"
#include "fake_pico.h"

namespace {

constexpr uint8_t address = 0x21;

std::vector<uint8_t> bytes_of(const std::string &text) { return {text.begin(), text.end()}; }

struct Received {
    std::vector<int> counts;
    std::string bytes;
};

Received &received() {
    static Received r;
    return r;
}

void on_receive(int count) {
    received().counts.push_back(count);
    while (Wire.available() != 0) {
        received().bytes.push_back(static_cast<char>(Wire.read()));
    }
}

int &next_reply() {
    static int value = 'a';
    return value;
}

void on_request() { Wire.write(static_cast<uint8_t>(next_reply()++)); }

void on_request_two() {
    const std::array<uint8_t, 2> reply{'x', 'y'};
    Wire.write(reply.data(), reply.size());
}

void test_instances(Checker &expect) {
    expect(Wire.i2c() == i2c0 && Wire1.i2c() == i2c1, "Wire is i2c0 and Wire1 is i2c1");
}

void test_master_buffer(Checker &expect) {
    fake_pico_reset();
    Wire1.begin();
    Wire1.beginTransmission(address);
    expect(Wire1.write(uint8_t{1}) == 1, "a byte goes into the buffer");
    const std::array<uint8_t, 40> big{};
    expect(Wire1.write(big.data(), big.size()) == WIRE_BUFFER_LENGTH - 1, "a long write is cut to the buffer");
    expect(Wire1.write(uint8_t{2}) == 0, "a full buffer takes no more");
    expect(Wire1.endTransmission() == 4, "nobody at the address: other error");
    expect(Wire1.requestFrom(address, 4, true) == 0, "a failed read returns no bytes");
    expect(Wire1.available() == 0 && Wire1.read() == -1 && Wire1.peek() == -1, "and leaves nothing to read");
}

void test_slave(Checker &expect) {
    fake_pico_reset();
    Wire.onReceive(&on_receive);
    Wire.onRequest(&on_request);
    Wire.begin(address);
    Wire1.begin();

    Wire1.beginTransmission(address);
    const std::vector<uint8_t> hello = bytes_of("hello");
    Wire1.write(hello.data(), hello.size());
    expect(Wire1.endTransmission() == 0, "a complete write succeeds");
    expect(received().counts == std::vector<int>{5} && received().bytes == "hello",
           "the slave gets the bytes in one receive call at the stop");

    expect(Wire1.requestFrom(address, 3, true) == 3, "the master reads three bytes");
    expect(Wire1.peek() == 'a', "peek shows the next byte");
    expect(Wire1.available() == 3, "without taking it");
    std::string reply;
    while (Wire1.available() != 0) {
        reply.push_back(static_cast<char>(Wire1.read()));
    }
    expect(reply == "abc", "each byte comes from one request call");

    // A write the slave stops acknowledging part way.
    fake_pico.ack_limit = 2;
    Wire1.beginTransmission(address);
    Wire1.write(hello.data(), hello.size());
    expect(Wire1.endTransmission() == 3, "a write cut short by a NACK reports it");
    fake_pico.ack_limit = -1;
    expect(received().bytes == "hellohe", "the slave keeps what it acknowledged");

    // More than the buffer holds: the rest is dropped.
    received().bytes.clear();
    received().counts.clear();
    const std::vector<uint8_t> long_message(40, 'z');
    expect(i2c_write_blocking(i2c1, address, long_message.data(), long_message.size(), false) == 40,
           "the bus takes the whole message");
    expect(received().counts == std::vector<int>{WIRE_BUFFER_LENGTH}, "the slave buffers what fits");

    // A request handler that writes two bytes while the FIFO is full.
    Wire.onRequest(&on_request_two);
    std::array<uint8_t, 1> one{};
    fake_pico.hw[0].status = 0;
    fake_pico.tx_full_polls = 2;
    Wire.write(uint8_t{'q'});
    expect(fake_pico.hw[0].data_cmd == 'q' && fake_pico.tx_full_polls == 0, "the slave waits for FIFO room");
    fake_pico.hw[0].status = 0;
    fake_pico.tx_full_polls = 1;
    const std::array<uint8_t, 2> pair{'r', 's'};
    expect(Wire.write(pair.data(), pair.size()) == 2, "a slave write of several bytes waits too");
    expect(i2c_read_blocking(i2c1, address, one.data(), one.size(), false) == 1 && one[0] == 'y',
           "the last byte written is the one on the bus");

    // A slave with no handlers ignores the master.
    Wire.onReceive(nullptr);
    Wire.onRequest(nullptr);
    Wire1.beginTransmission(address);
    Wire1.write(uint8_t{9});
    expect(Wire1.endTransmission() == 0, "a slave without a receive handler still acknowledges");
    expect(Wire1.requestFrom(address, 1, true) == 1, "and still answers a read");

    // begin() again switches the slave back to master mode.
    Wire.begin();
    expect(!fake_pico.slave_mode[0], "begin() without an address makes Wire a master again");
}

} // namespace

int main() {
    Checker expect;
    test_instances(expect);
    test_master_buffer(expect);
    test_slave(expect);
    if (expect.failures() != 0) {
        std::cerr << expect.failures() << " expectation(s) failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "all Wire tests passed\n";
    return EXIT_SUCCESS;
}
