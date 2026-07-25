// SPDX-License-Identifier: MIT
// kernel/arch/pic.c — 8259 PIC driver implementation for x86_64.

#include <kernel/arch/pic.h>
#include <kernel/arch/idt.h>
#include <stdint.h>

/* ---- I/O port helpers ---- */
static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

/**
 * pic_remap — remap the PIC to new offset vectors.
 * @offset1: New offset for master PIC (IRQ_BASE = 32)
 * @offset2: New offset for slave PIC (IRQ_BASE + 8 = 40)
 */
static void pic_remap(uint8_t offset1, uint8_t offset2)
{
    /* Save current masks */
    uint8_t mask1 = inb(PIC1_DATA);
    uint8_t mask2 = inb(PIC2_DATA);

    /* Start initialization sequence (ICW1) */
    outb(PIC1_CMD, PIC_INIT);
    outb(PIC2_CMD, PIC_INIT);

    /* Set vector offsets (ICW2) */
    outb(PIC1_DATA, offset1);
    outb(PIC2_DATA, offset2);

    /* Configure cascade (ICW3) */
    outb(PIC1_DATA, 1 << 2);  /* Slave PIC at IRQ2 */
    outb(PIC2_DATA, 2);       /* Slave identity */

    /* Set 8086 mode (ICW4) */
    outb(PIC1_DATA, PIC_ICW4_8086);
    outb(PIC2_DATA, PIC_ICW4_8086);

    /* Restore masks */
    outb(PIC1_DATA, mask1);
    outb(PIC2_DATA, mask2);
}

/**
 * pic_init — remap the 8259 PIC to IRQ_BASE (32).
 * The default IRQs 0-15 conflict with CPU exceptions, so we remap them
 * to vectors 32-47. This follows the standard PC/AT remapping scheme.
 */
void pic_init(void)
{
    /* Remap PIC to vectors 32-47 */
    pic_remap(IRQ_BASE, IRQ_BASE + 8);

    /* Mask all IRQs initially */
    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);
}

/**
 * pic_send_eoi — send End of Interrupt to the PIC.
 * @irq: IRQ number (0-15)
 */
void pic_send_eoi(uint8_t irq)
{
    if (irq >= 8) {
        /* Send EOI to slave PIC */
        outb(PIC2_CMD, PIC_EOI);
    }
    /* Always send EOI to master PIC */
    outb(PIC1_CMD, PIC_EOI);
}

/**
 * pic_mask — mask (disable) an IRQ line.
 * @irq: IRQ number (0-15)
 */
void pic_mask(uint8_t irq)
{
    uint16_t port;
    uint8_t mask;

    if (irq < 8) {
        port = PIC1_DATA;
    } else {
        port = PIC2_DATA;
        irq -= 8;
    }

    mask = inb(port) | (1 << irq);
    outb(port, mask);
}

/**
 * pic_unmask — unmask (enable) an IRQ line.
 * @irq: IRQ number (0-15)
 */
void pic_unmask(uint8_t irq)
{
    uint16_t port;
    uint8_t mask;

    if (irq < 8) {
        port = PIC1_DATA;
    } else {
        port = PIC2_DATA;
        irq -= 8;
    }

    mask = inb(port) & ~(1 << irq);
    outb(port, mask);
}

/**
 * pic_disable — disable both PICs (mask all IRQs).
 */
void pic_disable(void)
{
    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);
}
