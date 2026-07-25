/* SPDX-License-Identifier: MIT */
/* AeonKernel — linker.ld */
/* Higher-half x86_64 kernel layout */
/*
 * Design note (Intel SDM Vol.3 §5.1.3, §4.5):
 * The kernel is linked at virtual address 0xFFFFFFFF80010000 (higher-half).
 * The linker's AT() directive specifies the physical load address (0x10000),
 * so the binary is laid out for loading at 0x10000 in memory, but all code
 * references use the higher-half virtual address.
 *
 * Page table mapping (M0): Stage 2 maps PML4[511] → PDPT → PD with 2 MB
 * pages. The first 2 MB page maps virtual 0xFFFFFFFF80000000 → physical 0x0.
 * The kernel at physical 0x10000 is accessed at virtual 0xFFFFFFFF80010000
 * (offset 0x10000 within the 2 MB page). This is the same pattern Linux uses
 * for higher-half kernels on x86_64.
 *
 * The _phys_load_addr symbol allows the kernel to compute physical addresses
 * from virtual ones: phys_addr = virt_addr - KERNEL_VIRT + KERNEL_PHYS.
 */

ENTRY(_start)

SECTIONS
{
    /* Virtual base of the kernel in higher-half space.
     * Offset 0x10000 from the 2 MB page boundary so that virtual
     * KERNEL_VIRT maps to physical 0x10000 (where Stage 2 loads the kernel). */
    . = 0xFFFFFFFF80010000;

    /* Physical load address for AT() — where Stage 2 places the kernel */
    _virt_base   = .;
    _phys_base   = 0x10000;

    /* ── Read-only sections ──────────────────────────────────────────────────── */
    .text ALIGN(4K) : AT(ADDR(.text) - _virt_base + _phys_base)
    {
        /* Entry point must be first in the binary so Stage 2's jmp KERNEL_VIRT
         * reaches _start directly. The .text._start section is placed explicitly
         * before all other .text content. */
        *(.text._start)
        *(.text .text.*)
    }

    .rodata ALIGN(4K) : AT(ADDR(.rodata) - _virt_base + _phys_base)
    {
        *(.rodata)
        *(.rodata.*)
    }

    /* ── Read-write sections ─────────────────────────────────────────────────── */
    .data ALIGN(4K) : AT(ADDR(.data) - _virt_base + _phys_base)
    {
        *(.data)
        *(.data.*)
    }

    .bss ALIGN(4K) : AT(ADDR(.bss) - _virt_base + _phys_base)
    {
        _bss_start = .;
        *(.bss)
        *(.bss.*)
        *(COMMON)
        _bss_end = .;
    }

    /* ── Symbols for kernel ──────────────────────────────────────────────────── */
    _kernel_end = .;
    _kernel_phys_end = _kernel_end - _virt_base + _phys_base;
    _phys_load_addr = _phys_base;

    /* ── Discard unwanted sections ────────────────────────────────────────────── */
    /DISCARD/ :
    {
        *(.comment)
        *(.note.*)
        *(.eh_frame)
    }
}
