// SPDX-License-Identifier: MIT
// kernel/lib/string.c — Freestanding string/memory primitives.
//
// Kernel-internal replacements for libc string functions. All
// functions are prefixed with 'k' to avoid any collision with
// standard library symbols. These operate on raw memory with
// no libc dependency whatsoever.

#include <kernel/lib/string.h>
#include <kernel/types.h>

/**
 * kmemcpy - Copy memory area.
 * @dest: Destination buffer (must not overlap with @src)
 * @src:  Source buffer
 * @n:    Number of bytes to copy
 *
 * Copies @n bytes from @src to @dest. The buffers must not
 * overlap; for overlapping regions, use kmemmove() instead.
 * Returns @dest for chaining.
 */
void *kmemcpy(void *dest, const void *src, size_t n) {
    uint8_t       *d = (uint8_t *)dest;
    const uint8_t *s = (const uint8_t *)src;

    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dest;
}

/**
 * kmemmove - Copy memory area with overlap safety.
 * @dest: Destination buffer
 * @src:  Source buffer (may overlap with @dest)
 * @n:    Number of bytes to copy
 *
 * Copies @n bytes from @src to @dest, handling overlapping
 * regions correctly by copying in the appropriate direction.
 * Returns @dest for chaining.
 */
void *kmemmove(void *dest, const void *src, size_t n) {
    uint8_t       *d = (uint8_t *)dest;
    const uint8_t *s = (const uint8_t *)src;

    if (d < s) {
        /* Copy forward — dest is before src */
        for (size_t i = 0; i < n; i++) {
            d[i] = s[i];
        }
    } else if (d > s) {
        /* Copy backward — dest is after src (potential overlap) */
        for (size_t i = n; i > 0; i--) {
            d[i - 1] = s[i - 1];
        }
    }
    /* d == s: nothing to do */
    return dest;
}

/**
 * kmemset - Fill memory with a constant byte.
 * @dest: Destination buffer
 * @c:    Byte value to fill (converted to uint8_t)
 * @n:    Number of bytes to fill
 *
 * Writes @c (as a uint8_t) to each of the @n bytes starting
 * at @dest. Returns @dest for chaining.
 */
void *kmemset(void *dest, int c, size_t n) {
    uint8_t *d = (uint8_t *)dest;
    uint8_t  val = (uint8_t)c;

    for (size_t i = 0; i < n; i++) {
        d[i] = val;
    }
    return dest;
}

/**
 * kstrlen - Calculate the length of a null-terminated string.
 * @s: String to measure
 *
 * Counts the number of bytes in @s up to (but not including)
 * the null terminator. Returns the count as size_t.
 */
size_t kstrlen(const char *s) {
    size_t len = 0;
    while (s[len] != '\0') {
        len++;
    }
    return len;
}

/**
 * kstrcpy - Copy a null-terminated string.
 * @dest: Destination buffer (must have room for @src + null byte)
 * @src:  Source string
 *
 * Copies the entire string @src (including the null terminator)
 * into @dest. The destination buffer must be large enough.
 * Returns @dest for chaining.
 */
char *kstrcpy(char *dest, const char *src) {
    size_t i = 0;
    while (src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
    return dest;
}
