#include <stdint.h>
#include "include/gdt.h"

struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_middle;
    uint8_t access;
    uint8_t granularity;
    uint8_t base_high;
} __attribute__((packed));

struct gdt_pointer {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

struct tss_entry {
    uint32_t prev_tss;
    uint32_t esp0;
    uint32_t ss0;
    uint32_t esp1;
    uint32_t ss1;
    uint32_t esp2;
    uint32_t ss2;
    uint32_t cr3;
    uint32_t eip;
    uint32_t eflags;
    uint32_t eax;
    uint32_t ecx;
    uint32_t edx;
    uint32_t ebx;
    uint32_t esp;
    uint32_t ebp;
    uint32_t esi;
    uint32_t edi;
    uint32_t es;
    uint32_t cs;
    uint32_t ss;
    uint32_t ds;
    uint32_t fs;
    uint32_t gs;
    uint32_t ldt;
    uint16_t trap;
    uint16_t iomap_base;
} __attribute__((packed));

static struct gdt_entry gdt_entries[6];
static struct gdt_pointer gdt_ptr;
static struct tss_entry tss;

extern void gdt_flush(uint32_t);
extern void tss_flush(void);

static void gdt_set_entry(
    int index, uint32_t base, uint32_t limit,
    uint8_t access, uint8_t granularity
) {
    gdt_entries[index].base_low = base & 0xFFFF;
    gdt_entries[index].base_middle = (base >> 16) & 0xFF;
    gdt_entries[index].base_high = (base >> 24) & 0xFF;
    gdt_entries[index].limit_low = limit & 0xFFFF;
    gdt_entries[index].granularity =
        ((limit >> 16) & 0x0F) | (granularity & 0xF0);
    gdt_entries[index].access = access;
}

void gdt_set_kernel_stack(uint32_t stack_top)
{
    tss.esp0 = stack_top;
    tss.ss0 = GDT_KERNEL_DATA;
}

void gdt_initialize(void)
{
    gdt_ptr.limit = sizeof(gdt_entries) - 1;
    gdt_ptr.base = (uint32_t)(uintptr_t)gdt_entries;

    gdt_set_entry(0, 0, 0, 0, 0);
    gdt_set_entry(1, 0, 0xFFFFF, 0x9A, 0xCF);
    gdt_set_entry(2, 0, 0xFFFFF, 0x92, 0xCF);
    gdt_set_entry(3, 0, 0xFFFFF, 0xFA, 0xCF);
    gdt_set_entry(4, 0, 0xFFFFF, 0xF2, 0xCF);

    tss = (struct tss_entry){0};
    tss.ss0 = GDT_KERNEL_DATA;
    tss.iomap_base = sizeof(tss);

    gdt_set_entry(
        5,
        (uint32_t)(uintptr_t)&tss,
        sizeof(tss) - 1,
        0x89,
        0x00
    );

    gdt_flush((uint32_t)(uintptr_t)&gdt_ptr);
    tss_flush();
}
