// SPDX-License-Identifier: MIT
// kernel/arch/interrupt.c — Interrupt dispatch implementation.

#include <kernel/arch/interrupt.h>
#include <kernel/arch/pic.h>
#include <kernel/arch/idt.h>
#include <kernel/serial.h>
#include <kernel/vga.h>
#include <stdint.h>

/* ---- Timer tick counter ---- */
static uint64_t timer_ticks = 0;

/**
 * interrupt_dispatch — dispatch an interrupt to the appropriate handler.
 * @frame: Pointer to interrupt frame on stack
 */
void interrupt_dispatch(interrupt_frame_t *frame)
{
    uint64_t vector = frame->vector;

    /* Dispatch based on vector */
    if (vector >= IRQ_BASE && vector < IRQ_BASE + 16) {
        /* IRQ */
        uint8_t irq = vector - IRQ_BASE;
        switch (irq) {
            case IRQ_TIMER:
                timer_handler(frame);
                break;
            case IRQ_KEYBOARD:
                keyboard_handler(frame);
                break;
            default:
                /* Unhandled IRQ */
                break;
        }
        pic_send_eoi(irq);
    } else {
        /* Exception */
        /* TODO: Handle exceptions properly */
        serial_puts("Exception: ");
        serial_put_hex64(vector);
        serial_puts("\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }
}

/**
 * timer_handler — timer interrupt handler (IRQ0).
 */
void timer_handler(interrupt_frame_t *frame)
{
    (void)frame;
    timer_ticks++;

    /* Simple heartbeat every 100 ticks */
    if (timer_ticks % 100 == 0) {
        serial_puts("[TIMER] tick ");
        serial_put_dec(timer_ticks);
        serial_puts("\n");
    }
}

/**
 * keyboard_handler — keyboard interrupt handler (IRQ1).
 */
void keyboard_handler(interrupt_frame_t *frame)
{
    (void)frame;
    /* Read scancode from keyboard data port */
    uint8_t scancode;
    __asm__ volatile ("inb $0x60, %0" : "=a"(scancode));

    serial_puts("[KBD] scancode: ");
    serial_put_hex64(scancode);
    serial_puts("\n");
}
