// SPDX-License-Identifier: MIT
// kernel/arch/interrupts.S — x86_64 interrupt handler stubs.

.section .text

/* ---- Macro for interrupt handler stub ---- */
.macro INT_HANDLER name
.global \name
\name:
    push $0          /* Push dummy error code for exceptions without one */
    push \name
    jmp common_interrupt_handler
.endm

.macro INT_HANDLER_ERR name
.global \name
\name:
    push \name       /* Error code already pushed by CPU */
    jmp common_interrupt_handler
.endm

/* ---- Exception Handlers (Intel SDM Vol.3 §6.1) ---- */
INT_HANDLER x86_divide_error_handler
INT_HANDLER x86_debug_handler
INT_HANDLER x86_nmi_handler
INT_HANDLER x86_breakpoint_handler
INT_HANDLER x86_overflow_handler
INT_HANDLER x86_bound_range_handler
INT_HANDLER x86_invalid_opcode_handler
INT_HANDLER x86_device_not_avail_handler
INT_HANDLER_ERR x86_double_fault_handler
INT_HANDLER_ERR x86_invalid_tss_handler
INT_HANDLER_ERR x86_segment_not_present_handler
INT_HANDLER_ERR x86_stack_fault_handler
INT_HANDLER_ERR x86_general_protection_handler
INT_HANDLER_ERR x86_page_fault_handler
INT_HANDLER x86_x86_exception_handler
INT_HANDLER_ERR x86_alignment_check_handler
INT_HANDLER x86_machine_check_handler
INT_HANDLER x86_simd_exception_handler

/* ---- Common Interrupt Handler ---- */
.global common_interrupt_handler
common_interrupt_handler:
    /* Save all registers */
    push %rax
    push %rbx
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %rbp
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15

    /* Save data segment */
    mov %ds, %ax
    push %rax

    /* Load kernel data segment */
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs

    /* Call C handler (TODO: implement interrupt_dispatch) */
    /* mov %rsp, %rdi */
    /* call interrupt_dispatch */

    /* Restore data segment */
    pop %rax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs

    /* Restore all registers */
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rbp
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    pop %rax

    /* Clean up error code and vector number */
    add $16, %rsp

    /* Return from interrupt */
    iretq
