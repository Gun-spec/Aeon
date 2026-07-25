// SPDX-License-Identifier: MIT
// include/kernel/e820.h — E820 memory map types and constants.
//
// Defines the structure returned by BIOS INT 0x15 AX=E820 and the
// recognized entry type constants. The kernel receives this map from
// Stage 2 via registers (RDI=pointer, RSI=count).

#ifndef KERNEL_E820_H
#define KERNEL_E820_H

#include <kernel/types.h>

/* E820 memory map entry — 24-byte ACPI 3.0 format.
 *
 * Returned by successive INT 0x15 AX=E820 calls. Each entry
 * describes one contiguous region of physical address space.
 * Stored by the MBR at physical address 0x5000, passed to the
 * kernel via RDI (pointer) and RSI (count).
 */
typedef struct {
    uint64_t base;       /* Base address of this memory range */
    uint64_t length;     /* Length of this memory range in bytes */
    uint32_t type;       /* E820 type constant (see below) */
    uint32_t acpi_attrs; /* ACPI 3.0 extended attributes (bit 0 = enabled) */
} e820_entry_t;

/* E820 entry type constants */
#define E820_TYPE_USABLE       1  /* Available RAM — can be used by kernel */
#define E820_TYPE_RESERVED     2  /* Reserved — do not use */
#define E820_TYPE_ACPI_RECLAIM 3  /* ACPI tables — reclaimable after reading */
#define E820_TYPE_ACPI_NVS     4  /* ACPI NVS — preserve across S3 sleep */
#define E820_TYPE_UNUSABLE     5  /* Bad RAM — contains defects */

/* Maximum E820 entries we handle (MBR caps at 100 entries) */
#define E820_MAX_ENTRIES       100

/* Human-readable type names for debug printing */
static inline const char *e820_type_name(uint32_t type) {
    switch (type) {
    case E820_TYPE_USABLE:       return "Usable";
    case E820_TYPE_RESERVED:     return "Reserved";
    case E820_TYPE_ACPI_RECLAIM: return "ACPI Reclaim";
    case E820_TYPE_ACPI_NVS:     return "ACPI NVS";
    case E820_TYPE_UNUSABLE:     return "Unusable";
    default:                     return "Unknown";
    }
}

#endif /* KERNEL_E820_H */
