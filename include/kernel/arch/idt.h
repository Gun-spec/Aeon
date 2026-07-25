// SPDX-License-Identifier: MIT
// kernel/arch/idt.h — Interrupt Descriptor Table definitions for x86_64.

#ifndef _KERNEL_ARCH_IDT_H
#define _KERNEL_ARCH_IDT_H

#include <stdint.h>

/* ---- IDT Entry Structure (64-bit) ---- */
typedef struct {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;
    uint8_t  type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed)) idt_entry_t;

/* ---- IDT Pointer for LIDT instruction ---- */
typedef struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) idt_ptr_t;

/* ---- IDT Entry Types ---- */
#define IDT_TYPE_TASK_GATE       0x5
#define IDT_TYPE_INTERRUPT_GATE  0xE
#define IDT_TYPE_TRAP_GATE       0xF

/* ---- IDT Entry Attributes ---- */
#define IDT_PRESENT      (1 << 7)
#define IDT_DPL_0        (0 << 5)  /* Ring 0 */
#define IDT_DPL_3        (3 << 5)  /* Ring 3 */

/* ---- Exception Vectors (Intel SDM Vol.3 §6.1) ---- */
#define X86_DIVIDE_ERROR          0
#define X86_DEBUG                1
#define X86_NMI                  2
#define X86_BREAKPOINT           3
#define X86_OVERFLOW             4
#define X86_BOUND_RANGE          5
#define X86_INVALID_OPCODE       6
#define X86_DEVICE_NOT_AVAIL     7
#define X86_DOUBLE_FAULT         8
#define X86_INVALID_TSS          10
#define X86_SEGMENT_NOT_PRESENT  11
#define X86_STACK_FAULT          12
#define X86_GENERAL_PROTECTION   13
#define X86_PAGE_FAULT           14
#define X86_X86_EXCEPTION        16
#define X86_ALIGNMENT_CHECK      17
#define X86_MACHINE_CHECK        18
#define X86_SIMD_EXCEPTION       19

/* ---- IRQ Vectors (after exceptions) ---- */
#define IRQ_BASE                32
#define IRQ_TIMER               (IRQ_BASE + 0)
#define IRQ_KEYBOARD            (IRQ_BASE + 1)
#define IRQ_CASCADE             (IRQ_BASE + 2)
#define IRQ_COM2                (IRQ_BASE + 3)
#define IRQ_COM1                (IRQ_BASE + 4)
#define IRQ_LPT2                (IRQ_BASE + 5)
#define IRQ_FLOPPY              (IRQ_BASE + 6)
#define IRQ_LPT1                (IRQ_BASE + 7)
#define IRQ_RTC                 (IRQ_BASE + 8)
#define IRQ_MOUSE               (IRQ_BASE + 12)
#define IRQ_FPU                 (IRQ_BASE + 13)
#define IRQ_PRIMARY_ATA         (IRQ_BASE + 14)
#define IRQ_SECONDARY_ATA       (IRQ_BASE + 15)

/* ---- Total IDT entries ---- */
#define IDT_ENTRIES 256

/**
 * idt_init — initialise the IDT with all exception and IRQ handlers.
 * Sets up 256 entries pointing to default handlers.
 */
void idt_init(void);

/**
 * idt_set_gate — set an IDT entry with the given handler.
 * @vector:   Interrupt vector number
 * @handler:  Handler function address
 * @selector: Code segment selector
 * @type:     Gate type (interrupt/trap/task)
 * @dpl:      Descriptor privilege level
 */
void idt_set_gate(uint8_t vector, uint64_t handler,
                  uint16_t selector, uint8_t type, uint8_t dpl);

/**
 * idt_load — load the IDT using the LIDT instruction.
 */
void idt_load(void);

#endif /* _KERNEL_ARCH_IDT_H */
