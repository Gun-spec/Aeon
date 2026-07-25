// SPDX-License-Identifier: MIT
// kernel/arch/gdt.h — Global Descriptor Table definitions for x86_64.

#ifndef _KERNEL_ARCH_GDT_H
#define _KERNEL_ARCH_GDT_H

#include <stdint.h>

/* ---- GDT Entry Structure (64-bit) ---- */
typedef struct {
    uint64_t limit_low   : 16;
    uint64_t base_low    : 24;
    uint64_t type        : 4;
    uint64_t s           : 1;    /* System segment (0) or code/data (1) */
    uint64_t dpl         : 2;    /* Descriptor Privilege Level */
    uint64_t p           : 1;    /* Present */
    uint64_t limit_high  : 4;
    uint64_t avl         : 1;    /* Available */
    uint64_t l           : 1;    /* Long mode (64-bit) */
    uint64_t db          : 1;    /* Default size (32-bit vs 16-bit) */
    uint64_t g           : 1;    /* Granularity (4KB vs 1B) */
    uint64_t base_high   : 8;
} __attribute__((packed)) gdt_entry_t;

/* ---- TSS Structure (x86_64) ---- */
typedef struct {
    uint16_t limit0;
    uint16_t base0;
    uint8_t  base1;
    uint8_t  type;
    uint8_t  dpl;
    uint8_t  p;
    uint8_t  limit1;
    uint8_t  base2;
    uint32_t base3;
    uint32_t reserved;
} __attribute__((packed)) tss_descriptor_t;

typedef struct {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} __attribute__((packed)) tss_t;

/* ---- GDT Selector Indices ---- */
#define GDT_NULL        0
#define GDT_KERNEL_CODE 1
#define GDT_KERNEL_DATA 2
#define GDT_USER_CODE   3
#define GDT_USER_DATA   4
#define GDT_TSS_LOW     5
#define GDT_TSS_HIGH    6
#define GDT_ENTRIES     7

/* ---- Selector Values (RPL=0 for kernel, RPL=3 for user) ---- */
#define KERNEL_CS  ((GDT_KERNEL_CODE << 3) | 0)
#define KERNEL_DS  ((GDT_KERNEL_DATA << 3) | 0)
#define USER_CS    ((GDT_USER_CODE << 3) | 3)
#define USER_DS    ((GDT_USER_DATA << 3) | 3)

/**
 * gdt_init — initialise the GDT with kernel and user segments.
 * Sets up code/data segments for both ring 0 and ring 3, and loads the TSS.
 */
void gdt_init(void);

/**
 * tss_init — initialise the Task State Segment for ring transitions.
 * @rsp0: Kernel stack pointer for ring 3 → ring 0 transitions.
 */
void tss_init(uint64_t rsp0);

/**
 * tss_set_rsp0 — update the kernel stack pointer in the TSS.
 * @rsp0: New kernel stack pointer.
 */
void tss_set_rsp0(uint64_t rsp0);

#endif /* _KERNEL_ARCH_GDT_H */
