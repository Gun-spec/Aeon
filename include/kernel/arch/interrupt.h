// SPDX-License-Identifier: MIT
// kernel/arch/interrupt.h — Interrupt handling interface.

#ifndef _KERNEL_ARCH_INTERRUPT_H
#define _KERNEL_ARCH_INTERRUPT_H

#include <stdint.h>

/* ---- Interrupt Frame (pushed by CPU + handler stub) ---- */
typedef struct {
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t r11;
    uint64_t r10;
    uint64_t r9;
    uint64_t r8;
    uint64_t rbp;
    uint64_t rdi;
    uint64_t rsi;
    uint64_t rdx;
    uint64_t rcx;
    uint64_t rbx;
    uint64_t rax;
    uint64_t error_code;
    uint64_t vector;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
} __attribute__((packed)) interrupt_frame_t;

/**
 * interrupt_dispatch — dispatch an interrupt to the appropriate handler.
 * @frame: Pointer to interrupt frame on stack
 */
void interrupt_dispatch(interrupt_frame_t *frame);

/**
 * timer_handler — timer interrupt handler (IRQ0).
 */
void timer_handler(interrupt_frame_t *frame);

/**
 * keyboard_handler — keyboard interrupt handler (IRQ1).
 */
void keyboard_handler(interrupt_frame_t *frame);

#endif /* _KERNEL_ARCH_INTERRUPT_H */
