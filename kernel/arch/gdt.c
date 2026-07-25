// SPDX-License-Identifier: MIT
// kernel/arch/gdt.c — Global Descriptor Table implementation for x86_64.

#include <kernel/arch/gdt.h>
#include <kernel/lib/string.h>
#include <stdint.h>

/* ---- Static GDT storage ---- */
static gdt_entry_t gdt[GDT_ENTRIES];
static tss_t tss;

/* ---- GDT Pointer for LGDT instruction ---- */
typedef struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) gdt_ptr_t;

static gdt_ptr_t gdt_ptr = {
    .limit = sizeof(gdt) - 1,
    .base = (uint64_t)&gdt
};

/**
 * gdt_set_entry — set a GDT entry with the given parameters.
 * @num:      Entry index in the GDT
 * @base:     Base address
 * @limit:    Segment limit
 * @type:     Segment type (code/data)
 * @s:        System segment flag
 * @dpl:      Descriptor privilege level
 * @l:        Long mode flag
 * @db:       Default size flag
 * @g:        Granularity flag
 */
static void gdt_set_entry(uint32_t num, uint64_t base, uint64_t limit,
                          uint8_t type, uint8_t s, uint8_t dpl,
                          uint8_t l, uint8_t db, uint8_t g)
{
    gdt[num].limit_low  = limit & 0xFFFF;
    gdt[num].base_low   = base & 0xFFFFFF;
    gdt[num].type       = type;
    gdt[num].s          = s;
    gdt[num].dpl        = dpl;
    gdt[num].p          = 1;  /* Present */
    gdt[num].limit_high = (limit >> 16) & 0xF;
    gdt[num].avl        = 0;
    gdt[num].l          = l;
    gdt[num].db         = db;
    gdt[num].g          = g;
    gdt[num].base_high  = (base >> 24) & 0xFF;
}

/**
 * gdt_set_tss — set TSS descriptor entries (split into low/high for 64-bit).
 * @num_low:  Low entry index
 * @num_high: High entry index
 * @base:     TSS base address
 * @limit:    TSS limit
 */
static void gdt_set_tss(uint32_t num_low, uint32_t num_high,
                        uint64_t base, uint16_t limit)
{
    /* Low 64 bits of TSS descriptor */
    gdt[num_low].limit_low  = limit & 0xFFFF;
    gdt[num_low].base_low   = base & 0xFFFFFF;
    gdt[num_low].type       = 0x9;  /* Available 64-bit TSS */
    gdt[num_low].s          = 0;    /* System segment */
    gdt[num_low].dpl        = 0;    /* Ring 0 */
    gdt[num_low].p          = 1;    /* Present */
    gdt[num_low].limit_high = (limit >> 16) & 0xF;
    gdt[num_low].avl        = 0;
    gdt[num_low].l          = 0;    /* Not long mode */
    gdt[num_low].db         = 0;
    gdt[num_low].g          = 0;    /* Byte granularity */
    gdt[num_low].base_high  = (base >> 24) & 0xFF;

    /* High 64 bits of TSS descriptor (base 32-63) */
    gdt[num_high].limit_low = (base >> 32) & 0xFFFF;
    gdt[num_high].base_low  = (base >> 48) & 0xFFFFFF;
    gdt[num_high].type      = 0;
    gdt[num_high].s         = 0;
    gdt[num_high].dpl       = 0;
    gdt[num_high].p         = 0;
    gdt[num_high].limit_high= 0;
    gdt[num_high].avl       = 0;
    gdt[num_high].l         = 0;
    gdt[num_high].db        = 0;
    gdt[num_high].g         = 0;
    gdt[num_high].base_high = (base >> 56) & 0xFF;
}

/**
 * gdt_load — load the GDT and update segment registers.
 * Uses the LGDT instruction and reloads all segment registers.
 */
static void gdt_load(void)
{
    __asm__ volatile (
        "lgdt %0\n"
        "mov $0x10, %%ax\n"    /* Kernel data selector */
        "mov %%ax, %%ds\n"
        "mov %%ax, %%es\n"
        "mov %%ax, %%fs\n"
        "mov %%ax, %%gs\n"
        "mov %%ax, %%ss\n"
        :
        : "m" (gdt_ptr)
        : "ax", "memory"
    );
}

/**
 * tss_load — load the Task State Segment.
 * Uses the LTR instruction with the TSS selector.
 */
static void tss_load(void)
{
    uint16_t tss_sel = (GDT_TSS_LOW << 3);
    __asm__ volatile ("ltr %0" : : "r" (tss_sel));
}

/**
 * gdt_init — initialise the GDT with kernel and user segments.
 * Sets up code/data segments for both ring 0 and ring 3, and loads the TSS.
 */
void gdt_init(void)
{
    /* Clear GDT */
    kmemset(&gdt, 0, sizeof(gdt));

    /* Null descriptor (required by specification) */
    gdt_set_entry(GDT_NULL, 0, 0, 0, 0, 0, 0, 0, 0);

    /* Kernel code segment (64-bit, ring 0) */
    gdt_set_entry(GDT_KERNEL_CODE, 0, 0xFFFFF,
                   0xA,    /* Execute/read, code */
                   1,      /* Code/data */
                   0,      /* Ring 0 */
                   1,      /* Long mode */
                   0,      /* Default size ignored in long mode */
                   1);     /* 4KB granularity */

    /* Kernel data segment (64-bit, ring 0) */
    gdt_set_entry(GDT_KERNEL_DATA, 0, 0xFFFFF,
                   0x2,    /* Read/write, data */
                   1,      /* Code/data */
                   0,      /* Ring 0 */
                   0,      /* Not long mode */
                   1,      /* 32-bit */
                   1);     /* 4KB granularity */

    /* User code segment (64-bit, ring 3) */
    gdt_set_entry(GDT_USER_CODE, 0, 0xFFFFF,
                   0xA,    /* Execute/read, code */
                   1,      /* Code/data */
                   3,      /* Ring 3 */
                   1,      /* Long mode */
                   0,      /* Default size ignored in long mode */
                   1);     /* 4KB granularity */

    /* User data segment (64-bit, ring 3) */
    gdt_set_entry(GDT_USER_DATA, 0, 0xFFFFF,
                   0x2,    /* Read/write, data */
                   1,      /* Code/data */
                   3,      /* Ring 3 */
                   0,      /* Not long mode */
                   1,      /* 32-bit */
                   1);     /* 4KB granularity */

    /* Clear TSS */
    kmemset(&tss, 0, sizeof(tss));

    /* Set up TSS descriptor (split into two entries for 64-bit) */
    gdt_set_tss(GDT_TSS_LOW, GDT_TSS_HIGH, (uint64_t)&tss, sizeof(tss) - 1);

    /* Load GDT and TSS */
    gdt_load();
    tss_load();
}

/**
 * tss_init — initialise the Task State Segment for ring transitions.
 * @rsp0: Kernel stack pointer for ring 3 → ring 0 transitions.
 */
void tss_init(uint64_t rsp0)
{
    kmemset(&tss, 0, sizeof(tss));
    tss.rsp0 = rsp0;
    tss.iomap_base = sizeof(tss);  /* No I/O permission bitmap */
    tss_load();
}

/**
 * tss_set_rsp0 — update the kernel stack pointer in the TSS.
 * @rsp0: New kernel stack pointer.
 */
void tss_set_rsp0(uint64_t rsp0)
{
    tss.rsp0 = rsp0;
}
