/* Host stand-in for the Pico SDK's pico/stdlib.h (see fake_pico.h). */
#ifndef FAKE_PICO_STDLIB_H
#define FAKE_PICO_STDLIB_H

#include "fake_pico.h"
#include "hardware/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PICO_DEFAULT_I2C_SDA_PIN 4
#define PICO_DEFAULT_I2C_SCL_PIN 5
#define GPIO_FUNC_I2C 3

bool stdio_init_all(void);
void gpio_init(uint gpio);
void gpio_set_function(uint gpio, int fn);
void gpio_pull_up(uint gpio);
void sleep_ms(uint32_t ms);
void hard_assert(bool condition);

#ifdef __cplusplus
}
#endif

#endif
