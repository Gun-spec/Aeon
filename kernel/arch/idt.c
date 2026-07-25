// SPDX-License-Identifier: MIT
// kernel/arch/idt.c — Interrupt Descriptor Table implementation for x86_64.

#include <kernel/arch/idt.h>
#include <kernel/arch/gdt.h>
#include <kernel/lib/string.h>
#include <stdint.h>

/* ---- Static IDT storage ---- */
static idt_entry_t idt[IDT_ENTRIES];
static idt_ptr_t idt_ptr = {
    .limit = sizeof(idt) - 1,
    .base = (uint64_t)&idt
};

/* ---- Exception handler function pointers ---- */
typedef void (*exception_handler_t)(void);
static exception_handler_t exception_handlers[32];

/* ---- Default exception handler ---- */
static void default_exception_handler(void)
{
    /* TODO: Print exception info and halt */
    __asm__ volatile ("cli; hlt");
    for (;;) {}
}

/* ---- Assembly exception handler stubs (will be in .S file) ---- */
extern void x86_divide_error_handler(void);
extern void x86_debug_handler(void);
extern void x86_nmi_handler(void);
extern void x86_breakpoint_handler(void);
extern void x86_overflow_handler(void);
extern void x86_bound_range_handler(void);
extern void x86_invalid_opcode_handler(void);
extern void x86_device_not_avail_handler(void);
extern void x86_double_fault_handler(void);
extern void x86_invalid_tss_handler(void);
extern void x86_segment_not_present_handler(void);
extern void x86_stack_fault_handler(void);
extern void x86_general_protection_handler(void);
extern void x86_page_fault_handler(void);
extern void x86_x86_exception_handler(void);
extern void x86_alignment_check_handler(void);
extern void x86_machine_check_handler(void);
extern void x86_simd_exception_handler(void);

/**
 * idt_set_gate — set an IDT entry with the given handler.
 * @vector:   Interrupt vector number
 * @handler:  Handler function address
 * @selector: Code segment selector
 * @type:     Gate type (interrupt/trap/task)
 * @dpl:      Descriptor privilege level
 */
void idt_set_gate(uint8_t vector, uint64_t handler,
                  uint16_t selector, uint8_t type, uint8_t dpl)
{
    idt[vector].offset_low  = handler & 0xFFFF;
    idt[vector].selector    = selector;
    idt[vector].ist         = 0;  /* No IST stack */
    idt[vector].type_attr   = type | dpl | IDT_PRESENT;
    idt[vector].offset_mid  = (handler >> 16) & 0xFFFF;
    idt[vector].offset_high = (handler >> 32) & 0xFFFFFFFF;
    idt[vector].reserved    = 0;
}

/**
 * idt_load — load the IDT using the LIDT instruction.
 */
void idt_load(void)
{
    __asm__ volatile ("lidt %0" : : "m" (idt_ptr));
}

/**
 * idt_init — initialise the IDT with all exception and IRQ handlers.
 * Sets up 256 entries pointing to default handlers.
 */
void idt_init(void)
{
    /* Clear IDT */
    kmemset(&idt, 0, sizeof(idt));

    /* Initialize all exception handlers to default */
    for (int i = 0; i < 32; i++) {
        exception_handlers[i] = default_exception_handler;
    }

    /* Set up exception handlers (Intel SDM Vol.3 §6.1) */
    idt_set_gate(X86_DIVIDE_ERROR,         (uint64_t)x86_divide_error_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_DEBUG,                (uint64_t)x86_debug_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_NMI,                  (uint64_t)x86_nmi_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_BREAKPOINT,           (uint64_t)x86_breakpoint_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_3);
    idt_set_gate(X86_OVERFLOW,             (uint64_t)x86_overflow_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_BOUND_RANGE,          (uint64_t)x86_bound_range_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_INVALID_OPCODE,       (uint64_t)x86_invalid_opcode_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_DEVICE_NOT_AVAIL,     (uint64_t)x86_device_not_avail_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_DOUBLE_FAULT,         (uint64_t)x86_double_fault_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_INVALID_TSS,          (uint64_t)x86_invalid_tss_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_SEGMENT_NOT_PRESENT,  (uint64_t)x86_segment_not_present_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_STACK_FAULT,          (uint64_t)x86_stack_fault_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_GENERAL_PROTECTION,   (uint64_t)x86_general_protection_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_PAGE_FAULT,           (uint64_t)x86_page_fault_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_X86_EXCEPTION,       (uint64_t)x86_x86_exception_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_ALIGNMENT_CHECK,      (uint64_t)x86_alignment_check_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_MACHINE_CHECK,        (uint64_t)x86_machine_check_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    idt_set_gate(X86_SIMD_EXCEPTION,       (uint64_t)x86_simd_exception_handler,
                 KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);

    /* IRQ handlers will be set up by PIC driver */
    for (int i = IRQ_BASE; i < IDT_ENTRIES; i++) {
        idt_set_gate(i, (uint64_t)default_exception_handler,
                     KERNEL_CS, IDT_TYPE_INTERRUPT_GATE, IDT_DPL_0);
    }

    /* Load IDT */
    idt_load();
}
