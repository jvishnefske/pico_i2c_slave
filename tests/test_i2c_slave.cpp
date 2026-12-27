// i2c_slave.c: interrupt decoding, transfer tracking, init and deinit, with
// the fake Pico SDK in place of the hardware.
#include <cstdlib>
#include <utility>
#include <vector>

#include "check.h"
#include "hardware/irq.h"
#include "i2c_fifo.h"
#include "i2c_slave.h"

namespace {

using Event = std::pair<unsigned, i2c_slave_event_t>;

std::vector<Event> &events() {
    static std::vector<Event> seen;
    return seen;
}

void record(i2c_inst_t *i2c, i2c_slave_event_t event) {
    events().emplace_back(i2c_hw_index(i2c), event);
    if (event == I2C_SLAVE_RECEIVE) {
        (void)i2c_read_byte(i2c);
    } else if (event == I2C_SLAVE_REQUEST) {
        i2c_write_byte(i2c, 0x5a);
    }
}

/** Raises the interrupt bits on instance index as the block would. */
void interrupt(unsigned index, uint32_t bits) {
    i2c_hw_t &hw = fake_pico.hw[index];
    hw.intr_stat = bits;
    hw.status |= I2C_IC_STATUS_RFNE_BITS | I2C_IC_STATUS_TFNF_BITS;
    fake_pico.irq_handler[index]();
    hw.intr_stat = 0;
}

void test_init(Checker &expect) {
    fake_pico_reset();
    i2c_slave_init(i2c0, 0x17, &record);
    expect(fake_pico.slave_mode[0] && fake_pico.slave_address[0] == 0x17, "init puts i2c0 in slave mode");
    const uint32_t wanted = I2C_IC_INTR_MASK_M_RX_FULL_BITS | I2C_IC_INTR_MASK_M_RD_REQ_BITS |
                            I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS | I2C_IC_INTR_MASK_M_STOP_DET_BITS |
                            I2C_IC_INTR_MASK_M_START_DET_BITS;
    expect(fake_pico.hw[0].intr_mask == wanted, "init unmasks the five slave interrupts");
    expect(fake_pico.irq_enabled[0] && fake_pico.irq_handler[0] != nullptr, "init installs the i2c0 handler");
    expect(!fake_pico.irq_enabled[1] && fake_pico.irq_handler[1] == nullptr, "i2c1 is left alone");
}

void test_events(Checker &expect) {
    events().clear();
    interrupt(0, 0);
    expect(events().empty(), "no interrupt bit, no event");
    interrupt(0, I2C_IC_INTR_STAT_R_STOP_DET_BITS);
    expect(events().empty(), "a stop with no transfer in progress is no event");
    interrupt(0, I2C_IC_INTR_STAT_R_RX_FULL_BITS);
    interrupt(0, I2C_IC_INTR_STAT_R_STOP_DET_BITS);
    expect(events() == std::vector<Event>{{0, I2C_SLAVE_RECEIVE}, {0, I2C_SLAVE_FINISH}},
           "received data, then a stop finishes the transfer");

    events().clear();
    interrupt(0, I2C_IC_INTR_STAT_R_RD_REQ_BITS);
    expect(fake_pico.hw[0].data_cmd == 0x5a, "the handler answers a read request");
    interrupt(0, I2C_IC_INTR_STAT_R_START_DET_BITS);
    expect(events() == std::vector<Event>{{0, I2C_SLAVE_REQUEST}, {0, I2C_SLAVE_FINISH}},
           "a restart finishes the transfer too");

    events().clear();
    interrupt(0, I2C_IC_INTR_STAT_R_RD_REQ_BITS);
    interrupt(0, I2C_IC_INTR_STAT_R_TX_ABRT_BITS);
    expect(events() == std::vector<Event>{{0, I2C_SLAVE_REQUEST}, {0, I2C_SLAVE_FINISH}},
           "an aborted transmission finishes the transfer");

    events().clear();
    interrupt(0, I2C_IC_INTR_STAT_R_STOP_DET_BITS | I2C_IC_INTR_STAT_R_RX_FULL_BITS);
    interrupt(0, I2C_IC_INTR_STAT_R_START_DET_BITS | I2C_IC_INTR_STAT_R_RD_REQ_BITS);
    expect(events() == std::vector<Event>{{0, I2C_SLAVE_RECEIVE}, {0, I2C_SLAVE_FINISH}, {0, I2C_SLAVE_REQUEST}},
           "the end of the last transfer is handled before new data");
}

void test_second_instance(Checker &expect) {
    events().clear();
    i2c_slave_init(i2c1, 0x42, &record);
    expect(fake_pico.slave_mode[1] && fake_pico.slave_address[1] == 0x42, "init puts i2c1 in slave mode");
    interrupt(1, I2C_IC_INTR_STAT_R_RX_FULL_BITS);
    interrupt(1, I2C_IC_INTR_STAT_R_STOP_DET_BITS);
    expect(events() == std::vector<Event>{{1, I2C_SLAVE_RECEIVE}, {1, I2C_SLAVE_FINISH}},
           "i2c1 events name i2c1");
}

void test_deinit(Checker &expect) {
    i2c_slave_deinit(i2c0);
    expect(!fake_pico.slave_mode[0], "deinit restores master mode");
    expect(fake_pico.hw[0].intr_mask == I2C_IC_INTR_MASK_RESET, "deinit restores the reset interrupt mask");
    expect(!fake_pico.irq_enabled[0] && fake_pico.irq_handler[0] == nullptr, "deinit removes the i2c0 handler");
    i2c_slave_deinit(i2c1);
    expect(!fake_pico.irq_enabled[1] && fake_pico.irq_handler[1] == nullptr, "deinit removes the i2c1 handler");
    // After deinit the instance can be set up again with a new handler.
    i2c_slave_init(i2c0, 0x18, &record);
    expect(fake_pico.slave_address[0] == 0x18, "a deinitialised instance can be initialised again");
    i2c_slave_deinit(i2c0);
}

} // namespace

int main() {
    Checker expect;
    test_init(expect);
    test_events(expect);
    test_second_instance(expect);
    test_deinit(expect);
    if (expect.failures() != 0) {
        std::cerr << expect.failures() << " expectation(s) failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "all i2c_slave tests passed\n";
    return EXIT_SUCCESS;
}
