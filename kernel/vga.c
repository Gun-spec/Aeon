// SPDX-License-Identifier: MIT
// kernel/vga.c — VGA text mode (80x25) console driver.
//
// Direct output to the VGA text buffer at physical address 0xB8000.
// The first 4MB is identity-mapped by Stage 2, so we access the
// buffer via its physical/identity-mapped address using a pointer
// variable (required for -mcmodel=kernel to avoid 32-bit absolute
// addressing of low addresses).

#include <kernel/vga.h>
#include <kernel/lib/string.h>
#include <kernel/types.h>

/* ---- Internal state ---- */

/* Pointer to VGA text buffer (stored as variable for -mcmodel=kernel
 * compatibility — indirect access through a register avoids 32-bit
 * absolute addressing that would overflow for low physical addresses). */
static volatile vga_cell_t *g_vga_buffer = (volatile vga_cell_t *)VGA_BUFFER_ADDR;

/* Current cursor position and text attribute */
static int    g_vga_col   = 0;
static int    g_vga_row   = 0;
static uint8_t g_vga_attr = VGA_ATTR_DEFAULT;

/* ---- Internal helpers ---- */

/**
 * vga_scroll - Scroll the screen up by one line.
 *
 * Copies each row to the row above it, clears the bottom row.
 * Called when the cursor moves past the last row.
 */
static void vga_scroll(void) {
    /* Copy rows 1-24 into rows 0-23 using memmove for efficiency */
    kmemmove((void *)g_vga_buffer, (void *)(g_vga_buffer + VGA_COLS), 
             (VGA_ROWS - 1) * VGA_COLS * sizeof(vga_cell_t));
    
    /* Clear the bottom row */
    vga_cell_t clear_cell = { .ch = ' ', .attr = g_vga_attr };
    for (int col = 0; col < VGA_COLS; col++) {
        g_vga_buffer[(VGA_ROWS - 1) * VGA_COLS + col] = clear_cell;
    }
}

/**
 * vga_advance - Advance cursor after writing one character.
 *
 * Moves the cursor one position right. At end of line, wraps
 * to the next row. If past the last row, scrolls up.
 */
static void vga_advance(void) {
    g_vga_col++;
    if (g_vga_col >= VGA_COLS) {
        g_vga_col = 0;
        g_vga_row++;
    }
    if (g_vga_row >= VGA_ROWS) {
        vga_scroll();
        g_vga_row = VGA_ROWS - 1;
    }
}

/* ---- Public API ---- */

/**
 * vga_init - Initialise the VGA console.
 *
 * Clears the screen and resets the cursor to the top-left corner
 * with the default text attribute (light gray on black).
 */
void vga_init(void) {
    g_vga_col  = 0;
    g_vga_row  = 0;
    g_vga_attr = VGA_ATTR_DEFAULT;
    vga_clear();
}

/**
 * vga_clear - Clear the entire screen.
 *
 * Fills all 80x25 cells with spaces using the current attribute.
 * Resets the cursor to row 0, column 0.
 */
void vga_clear(void) {
    vga_cell_t clear_cell = { .ch = ' ', .attr = g_vga_attr };
    for (int i = 0; i < VGA_ROWS * VGA_COLS; i++) {
        g_vga_buffer[i] = clear_cell;
    }
    g_vga_col = 0;
    g_vga_row = 0;
}

/**
 * vga_putchar - Write one character to the VGA console.
 * @c: Character to write
 *
 * Handles newlines ('\n') and carriage returns ('\r') specially.
 * All other characters are written at the current cursor position
 * and the cursor is advanced. When the screen is full, it scrolls.
 */
void vga_putchar(char c) {
    if (c == '\n') {
        g_vga_col = 0;
        g_vga_row++;
        if (g_vga_row >= VGA_ROWS) {
            vga_scroll();
            g_vga_row = VGA_ROWS - 1;
        }
        return;
    }
    if (c == '\r') {
        g_vga_col = 0;
        return;
    }
    if (c == '\t') {
        /* Tab: advance to next 8-column boundary */
        g_vga_col = (g_vga_col + 8) & ~7;
        if (g_vga_col >= VGA_COLS) {
            g_vga_col = 0;
            g_vga_row++;
            if (g_vga_row >= VGA_ROWS) {
                vga_scroll();
                g_vga_row = VGA_ROWS - 1;
            }
        }
        return;
    }

    /* Write character at current position */
    int idx = g_vga_row * VGA_COLS + g_vga_col;
    g_vga_buffer[idx].ch   = (uint8_t)c;
    g_vga_buffer[idx].attr = g_vga_attr;

    vga_advance();
}

/**
 * vga_puts - Write a null-terminated string to the VGA console.
 * @s: String to write
 *
 * Iterates through each character in @s, calling vga_putchar().
 * Handles embedded newlines, tabs, and carriage returns.
 */
void vga_puts(const char *s) {
    while (*s != '\0') {
        vga_putchar(*s);
        s++;
    }
}

/**
 * vga_set_attr - Set the text attribute for subsequent writes.
 * @attr: VGA attribute byte (foreground | background << 4)
 *
 * The attribute byte encodes both foreground and background color.
 * Low 4 bits = foreground color (0-15), high 4 bits = background.
 */
void vga_set_attr(uint8_t attr) {
    g_vga_attr = attr;
}

/**
 * vga_get_attr - Get the current text attribute.
 * Returns the current VGA attribute byte.
 */
uint8_t vga_get_attr(void) {
    return g_vga_attr;
}

/**
 * vga_put_dec - Print a 32-bit unsigned decimal value.
 * @val: Value to print
 *
 * Prints the decimal representation of @val without leading zeros.
 * Zero is printed as "0".
 */
void vga_put_dec(uint32_t val) {
    if (val == 0) {
        vga_putchar('0');
        return;
    }
    char buf[12];
    int pos = 0;
    while (val > 0) {
        buf[pos++] = '0' + (val % 10);
        val /= 10;
    }
    /* Reverse */
    for (int i = pos - 1; i >= 0; i--) {
        vga_putchar(buf[i]);
    }
}

/**
 * vga_put_hex32 - Print a 32-bit value in hexadecimal.
 * @val: Value to print
 *
 * Prints "0x" prefix followed by 8 hex digits (leading zeros
 * included). Uses lowercase hex digits (0-9, a-f).
 */
void vga_put_hex32(uint32_t val) {
    static const char hex[] = "0123456789abcdef";
    vga_puts("0x");
    for (int i = 28; i >= 0; i -= 4) {
        vga_putchar(hex[(val >> i) & 0xF]);
    }
}

/**
 * vga_put_hex64 - Print a 64-bit value in hexadecimal.
 * @val: Value to print
 *
 * Prints "0x" prefix followed by 16 hex digits (leading zeros
 * included). Uses lowercase hex digits (0-9, a-f).
 */
void vga_put_hex64(uint64_t val) {
    static const char hex[] = "0123456789abcdef";
    vga_puts("0x");
    for (int i = 60; i >= 0; i -= 4) {
        vga_putchar(hex[(val >> i) & 0xF]);
    }
}
