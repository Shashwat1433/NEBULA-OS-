#include <stdint.h>
#include "include/vmm.h"
#include "include/heap.h"
#include "include/keyboard.h"
#include "include/shell.h"
#include "include/gdt.h"
#include "include/idt.h"
#include "include/terminal.h"
#include "include/panic.h"
#include "include/multiboot.h"
#include "include/pmm.h"

static void print_hex(uint32_t value)
{
    const char hex[] = "0123456789ABCDEF";
    char out[9];

    for (int i = 7; i >= 0; i--)
    {
        out[i] = hex[value & 0xF];
        value >>= 4;
    }

    out[8] = '\0';
    terminal_writestring("0x");
    terminal_writestring(out);
}

static void read_memory_map(struct multiboot_info *info)
{
    if (!(info->flags & MULTIBOOT_INFO_MEMORY_MAP))
        kernel_panic("No memory map!");

    terminal_writestring("\n--- MEMORY MAP ---\n");

    uint32_t offset = 0;

    while (offset < info->mmap_length)
    {
        struct multiboot_mmap_entry *entry =
            (struct multiboot_mmap_entry *)
            (uintptr_t)(info->mmap_addr + offset);

        if (entry->size < 20 ||
            entry->size + sizeof(entry->size) >
            info->mmap_length - offset)
            kernel_panic("Invalid memory map!");

        terminal_writestring("Base: ");
        print_hex((uint32_t)entry->addr);
        terminal_writestring(" Length: ");
        print_hex((uint32_t)entry->len);
        terminal_writestring("\n");

        offset += entry->size + sizeof(entry->size);
    }
}

void kernel_main(uint32_t magic, uint32_t multiboot_info_address)
{
    terminal_initialize();
    terminal_writestring("NEBULA OS\nKernel started.\n");

    if (magic != MULTIBOOT_BOOTLOADER_MAGIC)
        kernel_panic("Invalid Multiboot magic!");

    if (multiboot_info_address == 0)
        kernel_panic("Multiboot info is NULL!");

    gdt_initialize();
    idt_init();

    terminal_writestring("GDT initialized.\n");
    terminal_writestring("IDT initialized.\n");

    struct multiboot_info *info =
        (struct multiboot_info *)(uintptr_t)multiboot_info_address;

    read_memory_map(info);

    pmm_init(multiboot_info_address);
    terminal_writestring("PMM initialized.\n");

    uint32_t page = pmm_alloc_page();
    if (page == 0)
        kernel_panic("PMM allocation failed!");

    terminal_writestring("Allocated page: ");
    print_hex(page);
    terminal_writestring("\n");

    pmm_free_page(page);
    terminal_writestring("PMM test passed.\n");

    terminal_writestring("Initializing paging...\n");

    if (vmm_initialize() != 0)
        kernel_panic("VMM initialization failed!");

    terminal_writestring("Paging enabled.\n");

    uint32_t mapping_page = pmm_alloc_page();
    if (mapping_page == 0)
        kernel_panic("Mapping allocation failed!");

    if (vmm_map_page(0x00400000, mapping_page,
                     VMM_PAGE_WRITABLE) != 0)
    {
        pmm_free_page(mapping_page);
        kernel_panic("Mapping failed!");
    }

    volatile uint32_t *test =
        (volatile uint32_t *)0x00400000;

    *test = 0x12345678;

    if (*test != 0x12345678)
        kernel_panic("VMM read/write failed!");

    terminal_writestring("VMM test passed.\n");

    vmm_unmap_page(0x00400000);
    pmm_free_page(mapping_page);

    terminal_writestring("Initializing heap...\n");

    if (heap_initialize() != 0)
        kernel_panic("Heap initialization failed!");

    terminal_writestring("Heap initialized.\n");

    uint32_t *a = (uint32_t *)kmalloc(128);
    uint32_t *b = (uint32_t *)kmalloc(256);

    if (a == 0 || b == 0)
        kernel_panic("Heap allocation failed!");

    a[0] = 0xCAFEBABE;
    b[0] = 0x1234ABCD;

    if (a[0] != 0xCAFEBABE || b[0] != 0x1234ABCD)
        kernel_panic("Heap read/write failed!");

    terminal_writestring("Heap allocation test passed.\n");

    kfree(a);
    kfree(b);

    terminal_writestring("Heap memory freed.\n");
    terminal_writestring("NEBULA OS: HEAP TEST PASSED!\n");

    keyboard_initialize();
    shell_run();
}
