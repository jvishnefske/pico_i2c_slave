// Shared scenarios for the two example programs, which run master and slave
// on one board (i2c1 master, i2c0 slave at 0x17) over the simulated bus.
// Each scenario runs the example's main() (built as example_main) and ends
// the process with EXIT_SUCCESS only if every expectation held; the
// argument names the scenario, so each one gets a fresh process, as the
// board gets a fresh boot.
#ifndef TESTS_EXAMPLE_RUNNER_H
#define TESTS_EXAMPLE_RUNNER_H

#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "check.h"
#include "fake_pico.h"
#include "hardware/i2c.h"

namespace example {

inline constexpr uint8_t slave_address = 0x17;

inline Checker &expect() {
    static Checker checker;
    return checker;
}

[[noreturn]] inline void finish(const char *scenario) {
    if (expect().failures() != 0) {
        std::cerr << scenario << ": " << expect().failures() << " expectation(s) failed\n";
        std::exit(EXIT_FAILURE);
    }
    std::cout << scenario << " passed\n";
    std::exit(EXIT_SUCCESS);
}

/** Reads the slave's memory at address over the bus, as the master would. */
inline std::string read_slave_memory(uint8_t address, std::size_t count) {
    std::array<uint8_t, 64> buf{};
    if (i2c_write_blocking(i2c1, slave_address, &address, 1, true) != 1 ||
        i2c_read_blocking(i2c1, slave_address, buf.data(), count, false) != static_cast<int>(count)) {
        return {};
    }
    return {buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(count)};
}

/** Checks the board after eight messages were written and read back. */
inline void check_round_trip() {
    expect()(fake_pico.hard_assert_failures == 0, "every read back matches what was written");
    expect()(fake_pico.baudrate[0] == 100000 && fake_pico.baudrate[1] == 100000, "both instances run at 100 kHz");
    const uint32_t pins = (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7);
    expect()((fake_pico.gpio_init_mask & pins) == pins, "SDA and SCL of both instances are set up");
    expect()((fake_pico.gpio_pull_up_mask & pins) == pins, "and pulled up");
    expect()(fake_pico.slave_mode[0] && fake_pico.slave_address[0] == slave_address, "i2c0 is the slave");
    expect()(read_slave_memory(0x00, 24) == "Hello, I2C slave! - 0x00", "the first message is in the slave's memory");
    expect()(read_slave_memory(0xe0, 24) == "Hello, I2C slave! - 0xE0", "and the last one");
    expect()(read_slave_memory(0x05, 5) == ", I2C", "a read can start anywhere");
    finish("round-trip");
}

/** Checks that a write cut short was caught by one of the example's checks. */
inline void check_short_write_caught() {
    expect()(fake_pico.hard_assert_failures > 0, "a write cut short fails the example's checks");
    finish("short-write");
}

/** Runs the scenario named by argv[1] against example_main; never returns. */
[[noreturn]] inline void run(int argc, char **argv, int (*example_main)(), bool short_write_returns) {
    const std::string scenario = argc > 1 ? argv[1] : "";
    fake_pico_reset();
    if (scenario == "round-trip") {
        // The endless loop sleeps once per message; stop after a full lap
        // of the 256-byte memory (eight messages, 32 bytes apart).
        fake_pico.sleeps_left = 8;
        fake_pico.at_sleep_limit = &check_round_trip;
        example_main();
        expect()(false, "the example loops until stopped");
    } else if (scenario == "no-slave") {
        fake_pico.bus_error = true;
        example_main();
        // Reaching here means the example gave up and returned.
        expect()(fake_pico.sleeps_left == -1, "with no slave answering, the example returns at once");
    } else if (scenario == "short-write") {
        fake_pico.ack_limit = 10;
        fake_pico.sleeps_left = 1;
        fake_pico.at_sleep_limit = &check_short_write_caught;
        example_main();
        // Returning (instead of looping on) is how the Wire example reports it.
        expect()(short_write_returns, "a write cut short makes the example give up");
    } else {
        std::cerr << "unknown scenario '" << scenario << "'\n";
        std::exit(EXIT_FAILURE);
    }
    finish(scenario.c_str());
}

} // namespace example

#endif
