/*
 * Host stand-in for the parts of the Raspberry Pi Pico SDK this library and
 * its examples use. The two I2C instances share one simulated bus: a
 * transfer started on one instance in master mode raises, on the instance
 * in slave mode at that address, the interrupts the RP2040's DW_apb_i2c
 * block raises (START_DET, RX_FULL, RD_REQ, STOP_DET), one byte at a time,
 * so that the real interrupt handler in i2c_slave.c runs against it.
 */
#ifndef FAKE_PICO_H
#define FAKE_PICO_H

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned int uint;

/*
 * The SDK's __not_in_flash_func() and MIN() macros are defined on the
 * compiler command line (tests/CMakeLists.txt), as the SDK's headers do.
 */

/*
 * Registers of one I2C block, as far as the code under test uses them.
 * volatile as in the SDK: reading a clr_* register is what clears its
 * interrupt on the chip.
 */
typedef struct {
    volatile uint32_t intr_stat;
    volatile uint32_t intr_mask;
    volatile uint32_t status;
    volatile uint32_t data_cmd;
    volatile uint32_t rxflr;
    volatile uint32_t clr_tx_abrt;
    volatile uint32_t clr_start_det;
    volatile uint32_t clr_stop_det;
    volatile uint32_t clr_rd_req;
} i2c_hw_t;

typedef struct i2c_inst {
    i2c_hw_t *hw;
    uint index;
} i2c_inst_t;

/* What the simulation records and lets a test change. */
typedef struct {
    i2c_hw_t hw[2];
    bool slave_mode[2];
    uint8_t slave_address[2];
    uint baudrate[2];
    void (*irq_handler[2])(void);
    bool irq_enabled[2];
    /* Bytes a slave accepts in one write before it NACKs; -1: no limit. */
    int ack_limit;
    /* When set, every transfer fails as if no device answered. */
    bool bus_error;
    /* Transmit FIFO full reports left before it has room again. */
    int tx_full_polls;
    /*
     * sleep_ms() calls left before it calls at_sleep_limit, which must end
     * the program (exit()), since the examples loop forever; -1: no limit.
     */
    int sleeps_left;
    void (*at_sleep_limit)(void);
    /* hard_assert() failures seen. */
    int hard_assert_failures;
    /* Pins initialised with gpio_init() and pulled up. */
    uint32_t gpio_init_mask;
    uint32_t gpio_pull_up_mask;
} fake_pico_t;

extern fake_pico_t fake_pico;

/* Busy-wait hint (pico/platform.h); see fake_pico_t.tx_full_polls. */
void tight_loop_contents(void);

/* Resets the simulation: no slaves, no handlers, every bus works. */
void fake_pico_reset(void);


#ifdef __cplusplus
}
#endif

#endif
