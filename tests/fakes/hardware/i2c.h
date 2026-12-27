/* Host stand-in for the Pico SDK's hardware/i2c.h (see fake_pico.h). */
#ifndef FAKE_HARDWARE_I2C_H
#define FAKE_HARDWARE_I2C_H

#include "fake_pico.h"

#ifdef __cplusplus
extern "C" {
#endif

#define I2C_IC_INTR_STAT_R_RX_FULL_BITS 0x00000004u
#define I2C_IC_INTR_STAT_R_TX_ABRT_BITS 0x00000040u
#define I2C_IC_INTR_STAT_R_RD_REQ_BITS 0x00000020u
#define I2C_IC_INTR_STAT_R_STOP_DET_BITS 0x00000200u
#define I2C_IC_INTR_STAT_R_START_DET_BITS 0x00000400u
#define I2C_IC_INTR_MASK_M_RX_FULL_BITS 0x00000004u
#define I2C_IC_INTR_MASK_M_RD_REQ_BITS 0x00000020u
#define I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS 0x00000040u
#define I2C_IC_INTR_MASK_M_STOP_DET_BITS 0x00000200u
#define I2C_IC_INTR_MASK_M_START_DET_BITS 0x00000400u
#define I2C_IC_INTR_MASK_RESET 0x000008ffu
#define I2C_IC_STATUS_TFNF_BITS 0x00000002u
#define I2C_IC_STATUS_RFNE_BITS 0x00000008u

#define PICO_ERROR_GENERIC (-1)

extern i2c_inst_t *const i2c0;
extern i2c_inst_t *const i2c1;

uint i2c_init(i2c_inst_t *i2c, uint baudrate);
void i2c_set_slave_mode(i2c_inst_t *i2c, bool slave, uint8_t addr);
uint i2c_hw_index(i2c_inst_t *i2c);
i2c_hw_t *i2c_get_hw(i2c_inst_t *i2c);
size_t i2c_get_read_available(i2c_inst_t *i2c);
int i2c_write_blocking(i2c_inst_t *i2c, uint8_t addr, const uint8_t *src, size_t len, bool nostop);
int i2c_read_blocking(i2c_inst_t *i2c, uint8_t addr, uint8_t *dst, size_t len, bool nostop);

#ifdef __cplusplus
}
#endif

#endif
