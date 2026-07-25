// SPDX-License-Identifier: MIT
// include/kernel/vga.h — VGA text mode definitions and API.
//
// Defines the VGA text buffer structure and the public API for
// direct character/string/hex output to the 80x25 text screen.
// The VGA buffer is accessed via identity-mapped physical address
// 0xB8000 (first 4MB is identity-mapped by Stage 2 paging).

#ifndef KERNEL_VGA_H
#define KERNEL_VGA_H

#include <kernel/types.h>

/* VGA text buffer physical/identity-mapped address */
#define VGA_BUFFER_ADDR  0xB8000

/* VGA text mode dimensions */
#define VGA_COLS  80
#define VGA_ROWS  25

/* VGA default attribute: light gray (7) on black (0) */
#define VGA_ATTR_DEFAULT  0x07

/* VGA color palette */
#define VGA_COLOR_BLACK        0
#define VGA_COLOR_BLUE         1
#define VGA_COLOR_GREEN        2
#define VGA_COLOR_CYAN         3
#define VGA_COLOR_RED          4
#define VGA_COLOR_MAGENTA      5
#define VGA_COLOR_BROWN        6
#define VGA_COLOR_LIGHT_GRAY   7
#define VGA_COLOR_DARK_GRAY    8
#define VGA_COLOR_LIGHT_BLUE   9
#define VGA_COLOR_LIGHT_GREEN  10
#define VGA_COLOR_LIGHT_CYAN   11
#define VGA_COLOR_LIGHT_RED    12
#define VGA_COLOR_LIGHT_MAGENTA 13
#define VGA_COLOR_YELLOW       14
#define VGA_COLOR_WHITE        15

/* VGA character cell: character byte + attribute byte */
typedef struct {
    uint8_t ch;
    uint8_t attr;
} vga_cell_t;

/* Public API */
void     vga_init(void);
void     vga_clear(void);
void     vga_putchar(char c);
void     vga_puts(const char *s);
void     vga_set_attr(uint8_t attr);
uint8_t  vga_get_attr(void);
void     vga_put_dec(uint32_t val);
void     vga_put_hex32(uint32_t val);
void     vga_put_hex64(uint64_t val);

#endif /* KERNEL_VGA_H */
