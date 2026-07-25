// SPDX-License-Identifier: MIT
// kernel/serial.c — COM1 serial port driver (I/O port 0x3F8).
//
// Direct output to the first serial port using x86 I/O instructions.
// This driver is essential for QEMU -nographic mode, which redirects
// the serial port to the terminal but does NOT display VGA text output.
// Without serial output, the kernel appears to "hang" even if it boots
// correctly and prints to VGA.
//
// Initialization sequence (8-N-1, 115200 baud):
//   1. Disable interrupts
//   2. Set DLAB to configure baud rate divisor
//   3. Set divisor = 1 (115200 baud)
//   4. Configure line: 8 data bits, no parity, 1 stop bit
//   5. Enable FIFO with 14-byte threshold
//   6. Set modem control: DTR + RTS + OUT2
//
// All I/O uses inline assembly (outb/inb) because this is a
// freestanding kernel with no libc or I/O library.

#include <kernel/serial.h>
#include <kernel/types.h>

/* ── x86 I/O port helpers (freestanding, no libc) ──────────────────────────── */

static inline void outb(uint16_t port, uint8_t val)
{
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

/* ── Serial port initialization ────────────────────────────────────────────── */

/**
 * serial_init - Initialise COM1 serial port.
 *
 * Configures COM1 for 115200 baud, 8 data bits, no parity, 1 stop bit
 * (8-N-1). Enables the transmit FIFO so characters can be sent
 * without waiting for each one to finish on the wire.
 *
 * Called once during kernel startup before any serial output.
 */
void serial_init(void)
{
    uint16_t base = COM1_PORT;

    /* Disable all interrupts during configuration */
    outb(base + SERIAL_INT_ENABLE, 0x00);

    /* Enable DLAB (Divisor Latch Access Bit) to set baud rate */
    outb(base + SERIAL_LINE_CTRL, 0x80);

    /* Set divisor to 1 (lo byte) = 115200 baud.
     * High byte of divisor = 0. */
    outb(base + SERIAL_DATA, 0x01);
    outb(base + SERIAL_INT_ENABLE, 0x00);

    /* 8 data bits, no parity, 1 stop bit (8-N-1), DLAB off.
     * Line control register: bits 0-1 = word length (11 = 8 bits),
     * bit 2 = stop bits (0 = 1 stop bit), bits 3-5 = parity (000 = none). */
    outb(base + SERIAL_LINE_CTRL, 0x03);

    /* Enable FIFO, clear both TX/RX, 14-byte threshold.
     * FIFO control: bit 0 = enable, bit 1 = clear RX, bit 2 = clear TX,
     * bits 6-7 = threshold (11 = 14 bytes). */
    outb(base + SERIAL_FIFO_CTRL, 0xC7);

    /* Modem control: DTR (bit 0) + RTS (bit 1) + OUT2 (bit 3).
     * OUT2 enables the UART's interrupt output to the PIC. */
    outb(base + SERIAL_MODEM_CTRL, 0x0B);

    /* Keep interrupts disabled - this driver uses polling only */
}

/* ── Character output ──────────────────────────────────────────────────────── */

/**
 * serial_putchar - Write one character to COM1.
 * @c: Character to write
 *
 * Waits for the transmit holding register to be empty (line status
 * bit 5), then writes the character to the data register. Handles
 * newlines by sending CR+LF (the conventional serial line ending).
 *
 * The spin-wait on LSR_TX_EMPTY is safe in a bare-metal kernel
 * context — QEMU's emulated UART is always ready very quickly.
 */
void serial_putchar(char c)
{
    uint16_t base = COM1_PORT;

    /* Convert bare LF to CR+LF for proper terminal display */
    if (c == '\n') {
        /* Wait for TX buffer empty */
        while ((inb(base + SERIAL_LINE_STATUS) & SERIAL_LSR_TX_EMPTY) == 0)
            ;
        outb(base + SERIAL_DATA, '\r');
    }

    /* Wait for TX buffer empty */
    while ((inb(base + SERIAL_LINE_STATUS) & SERIAL_LSR_TX_EMPTY) == 0)
        ;
    outb(base + SERIAL_DATA, (uint8_t)c);
}

/**
 * serial_puts - Write a null-terminated string to COM1.
 * @s: String to write
 *
 * Iterates through each character, calling serial_putchar().
 * Handles embedded newlines (converted to CR+LF).
 */
void serial_puts(const char *s)
{
    while (*s != '\0') {
        serial_putchar(*s);
        s++;
    }
}

/**
 * serial_put_dec - Print a 32-bit unsigned decimal value.
 * @val: Value to print
 *
 * Prints the decimal representation of @val without leading zeros.
 * Zero is printed as "0".
 */
void serial_put_dec(uint32_t val)
{
    if (val == 0) {
        serial_putchar('0');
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
        serial_putchar(buf[i]);
    }
}

/**
 * serial_put_hex64 - Print a 64-bit value in hexadecimal.
 * @val: Value to print
 *
 * Prints "0x" prefix followed by 16 hex digits (lowercase, leading
 * zeros included).
 */
void serial_put_hex64(uint64_t val)
{
    static const char hex[] = "0123456789abcdef";
    serial_puts("0x");
    for (int i = 60; i >= 0; i -= 4) {
        serial_putchar(hex[(val >> i) & 0xF]);
    }
}
