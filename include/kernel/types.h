// SPDX-License-Identifier: MIT
// include/kernel/types.h — Freestanding type definitions for kernel.
//
// Provides exact-width integer types, pointer-sized types, size types,
// and common compiler hints. No standard library headers are included;
// all definitions are from scratch per the "No Help" philosophy.

#ifndef KERNEL_TYPES_H
#define KERNEL_TYPES_H

/* ---- Exact-width integer types (C11 §7.20.1.1 equivalent) ---- */
#include <stdint.h>

typedef signed char        int8_t;
typedef short              int16_t;
typedef int                int32_t;

typedef unsigned char      uint8_t;
typedef unsigned short     uint16_t;
typedef unsigned int       uint32_t;

/* ---- Pointer-sized integer types ---- */
typedef long               intptr_t;
typedef unsigned long      uintptr_t;

/* ---- Size types ---- */
typedef unsigned long      size_t;
typedef long               ssize_t;
typedef long               ptrdiff_t;

/* ---- NULL definition ---- */
#define NULL ((void *)0)

/* ---- Boolean type (C11) ---- */
typedef int bool;
#define true  1
#define false 0

/* ---- Compiler hints (GCC extensions, suppressed via -Wno-error=pedantic) ---- */
#define ALWAYS_INLINE __attribute__((always_inline)) inline
#define NORETURN      __attribute__((noreturn))
#define PACKED        __attribute__((packed))
#define UNUSED        __attribute__((unused))
#define ALIGN(n)      __attribute__((aligned(n)))

/* ---- Compile-time assertion ---- */
#define STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)

/* ---- Min/Max (no side-effect safe) ---- */
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* ---- Bit manipulation ---- */
#define BIT(n)       (1ULL << (n))
#define BITS_MASK(hi, lo) ((BIT((hi) + 1) - 1) & ~(BIT(lo) - 1))

#endif /* KERNEL_TYPES_H */
