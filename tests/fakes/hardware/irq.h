/* Host stand-in for the Pico SDK's hardware/irq.h (see fake_pico.h). */
#ifndef FAKE_HARDWARE_IRQ_H
#define FAKE_HARDWARE_IRQ_H

#include "fake_pico.h"

#ifdef __cplusplus
extern "C" {
#endif

#define I2C0_IRQ 23u
#define I2C1_IRQ 24u

typedef void (*irq_handler_t)(void);

void irq_set_exclusive_handler(uint num, irq_handler_t handler);
void irq_remove_handler(uint num, irq_handler_t handler);
void irq_set_enabled(uint num, bool enabled);

#ifdef __cplusplus
}
#endif

#endif
