#include <stdint.h>
#include "include/gdt.h"

struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_middle;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
} __attribute__((packed));

struct gdt_pointer {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

static struct gdt_entry gdt_entries[3];
static struct gdt_pointer gdt_ptr;

extern void gdt_flush(uint32_t);

static void gdt_set_entry(
    int index,
    uint32_t base,
    uint32_t limit,
    uint8_t access,
    uint8_t granularity
) {
    gdt_entries[index].base_low = base & 0xFFFF;
    gdt_entries[index].base_middle = (base >> 16) & 0xFF;
    gdt_entries[index].base_high = (base >> 24) & 0xFF;

    gdt_entries[index].limit_low = limit & 0xFFFF;
    gdt_entries[index].granularity =
        ((limit >> 16) & 0x0F) | (granularity & 0xF0);

    gdt_entries[index].access = access;
}

void gdt_initialize(void) {
    gdt_ptr.limit = sizeof(gdt_entries) - 1;
    gdt_ptr.base = (uint32_t)&gdt_entries;

    /* Entry 0: Null descriptor */
    gdt_set_entry(0, 0, 0, 0, 0);

    /* Entry 1: Kernel code segment */
    gdt_set_entry(1, 0, 0xFFFFF, 0x9A, 0xCF);

    /* Entry 2: Kernel data segment */
    gdt_set_entry(2, 0, 0xFFFFF, 0x92, 0xCF);

    gdt_flush((uint32_t)&gdt_ptr);
}
