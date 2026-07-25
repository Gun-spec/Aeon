// SPDX-License-Identifier: MIT
// include/kernel/serial.h — COM1 serial port definitions and API.
//
// Provides the public API for output to the first serial port (COM1,
// I/O port 0x3F8). This is essential for QEMU -nographic mode, which
// only displays serial output — VGA text mode is invisible without a
// graphical window.

#ifndef KERNEL_SERIAL_H
#define KERNEL_SERIAL_H

#include <kernel/types.h>

/* COM1 I/O base port (standard PC: COM1 = 0x3F8, COM2 = 0x2F8) */
#define COM1_PORT  0x3F8

/* Serial port register offsets from base */
#define SERIAL_DATA        0   /* Offset 0: Data register (read/write) */
#define SERIAL_INT_ENABLE  1   /* Offset 1: Interrupt enable register */
#define SERIAL_FIFO_CTRL   2   /* Offset 2: FIFO control register */
#define SERIAL_LINE_CTRL   3   /* Offset 3: Line control register (DLAB bit 7) */
#define SERIAL_MODEM_CTRL  4   /* Offset 4: Modem control register */
#define SERIAL_LINE_STATUS 5   /* Offset 5: Line status register (bit 5 = TX empty) */

/* Line status register bits */
#define SERIAL_LSR_TX_EMPTY  0x20  /* Bit 5: Transmit holding register empty */

/* Public API */
void     serial_init(void);
void     serial_putchar(char c);
void     serial_puts(const char *s);
void     serial_put_dec(uint32_t val);
void     serial_put_hex64(uint64_t val);

#endif /* KERNEL_SERIAL_H */
