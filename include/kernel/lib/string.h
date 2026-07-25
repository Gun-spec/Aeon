// SPDX-License-Identifier: MIT
// include/kernel/lib/string.h — Freestanding string/memory function API.
//
// Kernel-internal replacements for libc string functions. All names
// are prefixed with 'k' to avoid any ambiguity with standard library
// symbols. No standard library headers are included.

#ifndef KERNEL_LIB_STRING_H
#define KERNEL_LIB_STRING_H

#include <kernel/types.h>

/**
 * kmemcpy - Copy memory area.
 * @dest: Destination buffer (must not overlap with @src)
 * @src:  Source buffer
 * @n:    Number of bytes to copy
 * Returns @dest. Does not handle overlapping regions (use kmemmove
 * when overlap is possible).
 */
void    *kmemcpy(void *dest, const void *src, size_t n);

/**
 * kmemmove - Copy memory area with overlap safety.
 * @dest: Destination buffer
 * @src:  Source buffer (may overlap with @dest)
 * @n:    Number of bytes to copy
 * Returns @dest. Copies in the correct direction for overlapping
 * regions.
 */
void    *kmemmove(void *dest, const void *src, size_t n);

/**
 * kmemset - Fill memory with a constant byte.
 * @dest: Destination buffer
 * @c:    Byte value to fill (converted to uint8_t)
 * @n:    Number of bytes to fill
 * Returns @dest.
 */
void    *kmemset(void *dest, int c, size_t n);

/**
 * kstrlen - Calculate the length of a null-terminated string.
 * @s: String to measure
 * Returns the number of bytes in @s, excluding the null terminator.
 */
size_t   kstrlen(const char *s);

/**
 * kstrcpy - Copy a null-terminated string.
 * @dest: Destination buffer (must have room for @src + null byte)
 * @src:  Source string
 * Returns @dest.
 */
char    *kstrcpy(char *dest, const char *src);

#endif /* KERNEL_LIB_STRING_H */
