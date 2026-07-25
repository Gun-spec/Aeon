// SPDX-License-Identifier: MIT
// AeonKernel — kernel/main.c
// Kernel entry point: VGA + serial text printing, E820 memory map parsing
//
// Design note (Intel SDM Vol.3 §2.1, §15.4):
// The kernel entry receives two parameters from Stage 2 via the System V
// AMD64 calling convention: RDI = pointer to E820 memory map entries
// (physical address, identity-mapped), RSI = number of E820 entries.
// VGA text mode buffer is at physical 0xB8000, which is identity-mapped
// by our page tables (accessible via virtual 0xB8000 in the first 4 MB).
// Each VGA cell is 2 bytes: low byte = character (ASCII), high byte = attr
// (foreground in bits 0-3, background in bits 4-7). Default: light grey on
// black (0x07).
//
// Serial output (COM1 at I/O port 0x3F8) is essential for QEMU -nographic
// mode, which only displays serial output — VGA is invisible without a
// graphical window. All kernel messages are printed to both VGA and serial.

#include <kernel/types.h>
#include <kernel/vga.h>
#include <kernel/serial.h>
#include <kernel/e820.h>
#include <kernel/lib/string.h>
#include <kernel/arch/gdt.h>
#include <kernel/arch/idt.h>
#include <kernel/arch/pic.h>

/* External symbols from linker.ld */
extern char _bss_start;
extern char _bss_end;

/* ── Decimal formatting helper (dual VGA + serial) ─────────────────────────── */

static void put_dec(uint32_t val)
{
    vga_put_dec(val);
    serial_put_dec(val);
}

/* ── Hex formatting helper (dual VGA + serial) ─────────────────────────────── */

static void put_hex64(uint64_t val)
{
    vga_put_hex64(val);
    serial_put_hex64(val);
}

/* ── String formatting helper (dual VGA + serial) ──────────────────────────── */

static void puts_both(const char *s)
{
    vga_puts(s);
    serial_puts(s);
}

static void debug_step(const char *s)
{
    puts_both("[K] ");
    puts_both(s);
    puts_both("\n");
}

/* ── E820 memory map display ───────────────────────────────────────────────── */

static void print_e820_map(const e820_entry_t *entries, uint32_t count)
{
    puts_both("\nE820 Memory Map (");
    put_dec(count);
    puts_both(" entries):\n");

    for (uint32_t i = 0; i < count; i++) {
        uint64_t base   = entries[i].base;
        uint64_t length = entries[i].length;
        uint32_t type   = entries[i].type;

        put_dec(i);
        puts_both(": base=");
        put_hex64(base);
        puts_both(" len=");
        put_hex64(length);
        puts_both(" type=");
        puts_both(e820_type_name(type));
        puts_both("\n");
    }
}

/* ── Kernel entry point ─────────────────────────────────────────────────────── */
/*
 * _start is called from Stage 2's lm_entry with:
 *   RDI = physical pointer to E820 entries buffer (identity-mapped)
 *   RSI = number of E820 entries
 *
 * The VGA buffer at 0xB8000 is identity-mapped by our page tables, so we
 * can write to it directly using its physical address as a virtual address.
 * The serial port (COM1) uses x86 I/O port instructions, which work in
 * any addressing mode.
 */

void __attribute__((section(".text._start"))) _start(uint64_t e820_ptr, uint64_t e820_count)
{
    /* Zero BSS section - critical for uninitialized static variables */
    kmemset(&_bss_start, 0, &_bss_end - &_bss_start);

    /* Initialise serial first so early kernel progress is visible in -nographic. */
    serial_init();
    serial_puts("[K] Kernel entry point\n");
    serial_puts("[K] BSS cleared\n");

    vga_init();
    debug_step("VGA initialized");
    debug_step("Serial initialized");

    /* Initialise CPU primitives (M1) */
    debug_step("Initializing GDT");
    gdt_init();
    debug_step("GDT initialized");

    debug_step("Initializing IDT");
    idt_init();
    debug_step("IDT initialized");

    debug_step("Initializing PIC");
    pic_init();
    debug_step("PIC initialized");

    /* Enable timer IRQ (IRQ0) */
    pic_unmask(IRQ_TIMER);
    debug_step("Timer IRQ enabled");

    /* Enable interrupts */
    __asm__ volatile ("sti");
    debug_step("Interrupts enabled");

    /* Print boot success message to both VGA and serial.
     * VGA is visible in QEMU's graphical window; serial is
     * visible in -nographic mode (redirected to terminal). */
    puts_both("AeonKernel boot OK\n");
    debug_step("Boot banner printed");

    puts_both("[K] E820 ptr=");
    put_hex64(e820_ptr);
    puts_both(" count=");
    put_dec((uint32_t)e820_count);
    puts_both("\n");

    /* Parse and display E820 memory map */
    if (e820_count > 0 && e820_ptr != 0) {
        debug_step("Parsing E820 memory map");
        print_e820_map((const e820_entry_t *)e820_ptr, (uint32_t)e820_count);
        debug_step("E820 map display complete");
    } else {
        puts_both("WARNING: No E820 memory map received\n");
    }

    /* Halt — M1 milestone complete */
    debug_step("Entering idle halt with interrupts enabled");
    for (;;) {
        __asm__ volatile ("hlt");
    }
}
