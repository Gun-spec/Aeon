// SPDX-License-Identifier: MIT
// kernel/arch/pic.h — 8259 PIC driver for x86_64.

#ifndef _KERNEL_ARCH_PIC_H
#define _KERNEL_ARCH_PIC_H

#include <stdint.h>

/* ---- PIC I/O Ports ---- */
#define PIC1_CMD  0x20
#define PIC1_DATA 0x21
#define PIC2_CMD  0xA0
#define PIC2_DATA 0xA1

/* ---- PIC Commands ---- */
#define PIC_EOI      0x20  /* End of Interrupt */
#define PIC_INIT     0x11  /* Initialize */
#define PIC_ICW4_8086 0x01 /* 8086 mode */

/* ---- IRQ Lines (raw numbers 0-15, vectors are IRQ_BASE + these) ---- */
/* Vector definitions are in idt.h as IRQ_BASE + offset */

/**
 * pic_init — remap the 8259 PIC to IRQ_BASE (32).
 * The default IRQs 0-15 conflict with CPU exceptions, so we remap them
 * to vectors 32-47. This follows the standard PC/AT remapping scheme.
 */
void pic_init(void);

/**
 * pic_send_eoi — send End of Interrupt to the PIC.
 * @irq: IRQ number (0-15)
 */
void pic_send_eoi(uint8_t irq);

/**
 * pic_mask — mask (disable) an IRQ line.
 * @irq: IRQ number (0-15)
 */
void pic_mask(uint8_t irq);

/**
 * pic_unmask — unmask (enable) an IRQ line.
 * @irq: IRQ number (0-15)
 */
void pic_unmask(uint8_t irq);

/**
 * pic_disable — disable both PICs (mask all IRQs).
 */
void pic_disable(void);

#endif /* _KERNEL_ARCH_PIC_H */
