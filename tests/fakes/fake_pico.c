/* The simulated Pico: see fake_pico.h. */
#include "fake_pico.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/i2c.h"
#include "hardware/irq.h"
#include "pico/stdlib.h"

fake_pico_t fake_pico;

static i2c_inst_t instances[2] = {{&fake_pico.hw[0], 0}, {&fake_pico.hw[1], 1}};
i2c_inst_t *const i2c0 = &instances[0];
i2c_inst_t *const i2c1 = &instances[1];

void fake_pico_reset(void) {
    memset(&fake_pico, 0, sizeof(fake_pico));
    fake_pico.ack_limit = -1;
    fake_pico.sleeps_left = -1;
}

uint i2c_init(i2c_inst_t *i2c, uint baudrate) {
    fake_pico.baudrate[i2c->index] = baudrate;
    fake_pico.slave_mode[i2c->index] = false;
    return baudrate;
}

void i2c_set_slave_mode(i2c_inst_t *i2c, bool slave, uint8_t addr) {
    fake_pico.slave_mode[i2c->index] = slave;
    fake_pico.slave_address[i2c->index] = addr;
}

uint i2c_hw_index(i2c_inst_t *i2c) { return i2c->index; }

i2c_hw_t *i2c_get_hw(i2c_inst_t *i2c) { return i2c->hw; }

size_t i2c_get_read_available(i2c_inst_t *i2c) { return i2c->hw->rxflr; }

void irq_set_exclusive_handler(uint num, irq_handler_t handler) {
    assert(fake_pico.irq_handler[num - I2C0_IRQ] == NULL); /* exclusive */
    fake_pico.irq_handler[num - I2C0_IRQ] = handler;
}

void irq_remove_handler(uint num, irq_handler_t handler) {
    assert(fake_pico.irq_handler[num - I2C0_IRQ] == handler);
    fake_pico.irq_handler[num - I2C0_IRQ] = NULL;
}

void irq_set_enabled(uint num, bool enabled) { fake_pico.irq_enabled[num - I2C0_IRQ] = enabled; }

/* Raises the interrupts in bits on instance index, if it has them unmasked. */
static void raise(uint index, uint32_t bits) {
    i2c_hw_t *hw = &fake_pico.hw[index];
    hw->intr_stat = bits & hw->intr_mask;
    if (fake_pico.irq_enabled[index] && fake_pico.irq_handler[index] != NULL) {
        fake_pico.irq_handler[index]();
    }
    hw->intr_stat = 0;
}

/* The instance acting as slave at addr, or -1 if none answers. */
static int find_slave(const i2c_inst_t *master, uint8_t addr) {
    const uint other = 1 - master->index;
    if (fake_pico.bus_error || !fake_pico.slave_mode[other] || fake_pico.slave_address[other] != addr) {
        return -1;
    }
    return (int)other;
}

int i2c_write_blocking(i2c_inst_t *i2c, uint8_t addr, const uint8_t *src, size_t len, bool nostop) {
    const int slave = find_slave(i2c, addr);
    if (slave < 0) {
        return PICO_ERROR_GENERIC;
    }
    i2c_hw_t *hw = &fake_pico.hw[slave];
    raise((uint)slave, I2C_IC_INTR_STAT_R_START_DET_BITS);
    size_t sent = 0;
    while (sent < len && (fake_pico.ack_limit < 0 || sent < (size_t)fake_pico.ack_limit)) {
        hw->data_cmd = src[sent];
        hw->rxflr = 1;
        hw->status |= I2C_IC_STATUS_RFNE_BITS;
        raise((uint)slave, I2C_IC_INTR_STAT_R_RX_FULL_BITS);
        hw->rxflr = 0;
        hw->status &= ~I2C_IC_STATUS_RFNE_BITS;
        sent++;
    }
    if (sent < len) {
        /* The slave NACKed: the master aborts and stops. */
        raise((uint)slave, I2C_IC_INTR_STAT_R_STOP_DET_BITS);
        return (int)sent;
    }
    if (!nostop) {
        raise((uint)slave, I2C_IC_INTR_STAT_R_STOP_DET_BITS);
    }
    return (int)len;
}

int i2c_read_blocking(i2c_inst_t *i2c, uint8_t addr, uint8_t *dst, size_t len, bool nostop) {
    const int slave = find_slave(i2c, addr);
    if (slave < 0) {
        return PICO_ERROR_GENERIC;
    }
    i2c_hw_t *hw = &fake_pico.hw[slave];
    raise((uint)slave, I2C_IC_INTR_STAT_R_START_DET_BITS);
    for (size_t i = 0; i < len; i++) {
        hw->status |= I2C_IC_STATUS_TFNF_BITS;
        raise((uint)slave, I2C_IC_INTR_STAT_R_RD_REQ_BITS);
        dst[i] = (uint8_t)hw->data_cmd;
    }
    if (!nostop) {
        raise((uint)slave, I2C_IC_INTR_STAT_R_STOP_DET_BITS);
    }
    return (int)len;
}

bool stdio_init_all(void) { return true; }

void gpio_init(uint gpio) { fake_pico.gpio_init_mask |= 1u << gpio; }

void gpio_set_function(uint gpio, int fn) {
    assert(fn == GPIO_FUNC_I2C);
    assert((fake_pico.gpio_init_mask & (1u << gpio)) != 0);
}

void gpio_pull_up(uint gpio) { fake_pico.gpio_pull_up_mask |= 1u << gpio; }

void sleep_ms(uint32_t ms) {
    (void)ms;
    if (fake_pico.sleeps_left > 0 && --fake_pico.sleeps_left == 0) {
        if (fake_pico.at_sleep_limit != NULL) {
            fake_pico.at_sleep_limit();
        }
        fputs("sleep limit reached but the program was not ended\n", stderr);
        exit(EXIT_FAILURE);
    }
}

void hard_assert(bool condition) {
    if (!condition) {
        fake_pico.hard_assert_failures++;
    }
}

void tight_loop_contents(void) {
    /* While a test holds the transmit FIFOs full, each poll uses one up. */
    if (fake_pico.tx_full_polls > 0 && --fake_pico.tx_full_polls == 0) {
        fake_pico.hw[0].status |= I2C_IC_STATUS_TFNF_BITS;
        fake_pico.hw[1].status |= I2C_IC_STATUS_TFNF_BITS;
    }
}
