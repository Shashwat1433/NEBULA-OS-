#include <stdint.h>

#include "../include/vmm.h"

#define PAGE_ENTRIES 1024
#define IDENTITY_LIMIT 0x00400000U

#define PAGE_PRESENT  0x001
#define PAGE_WRITABLE 0x002
#define PAGE_USER     0x004

#define PAGE_MASK 0xFFFFF000U

/* Temporary virtual page used to access arbitrary physical frames. */
#define PHYSICAL_WINDOW 0xFFBFF000U
#define PHYSICAL_WINDOW_INDEX (PHYSICAL_WINDOW >> 22)

static uint32_t *page_directory = 0;
static uint32_t page_directory_physical = 0;

static uint32_t *kernel_page_directory = 0;
static vmm_address_space_t kernel_address_space = {0, 0};
static vmm_address_space_t *active_address_space = 0;

static uint32_t *physical_window_table = 0;

static void clear_page(uint32_t *page)
{
    for (uint32_t i = 0; i < PAGE_ENTRIES; i++)
        page[i] = 0;
}

static uint32_t allocate_low_page(void)
{
    uint32_t address = pmm_alloc_page();

    if (address == 0 || address >= IDENTITY_LIMIT)
    {
        if (address)
            pmm_free_page(address);

        return 0;
    }

    return address;
}

static void invalidate_page(uint32_t address)
{
    uint32_t cr0;

    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));

    if (cr0 & 0x80000000U)
    {
        __asm__ volatile (
            "invlpg (%0)"
            :
            : "r"((uintptr_t)address)
            : "memory"
        );
    }
}

int vmm_initialize(void)
{
    if (page_directory)
        return 0;

    uint32_t directory_address = allocate_low_page();
    if (!directory_address)
        return -1;

    uint32_t table_address = allocate_low_page();
    if (!table_address)
    {
        pmm_free_page(directory_address);
        return -1;
    }

    uint32_t window_table_address = allocate_low_page();
    if (!window_table_address)
    {
        pmm_free_page(table_address);
        pmm_free_page(directory_address);
        return -1;
    }

    uint32_t *directory = (uint32_t *)(uintptr_t)directory_address;
    uint32_t *table = (uint32_t *)(uintptr_t)table_address;

    physical_window_table =
        (uint32_t *)(uintptr_t)window_table_address;

    clear_page(directory);
    clear_page(table);
    clear_page(physical_window_table);

    /* Identity-map physical memory from 4 KB through 4 MB. */
    for (uint32_t i = 1; i < PAGE_ENTRIES; i++)
    {
        table[i] = (i * PAGE_SIZE) |
                   PAGE_PRESENT |
                   PAGE_WRITABLE;
    }

    directory[0] = table_address |
                   PAGE_PRESENT |
                   PAGE_WRITABLE;

    /*
     * Keep the physical window page table in a shared kernel PDE.
     * Every process address space copies PDE 768 through 1023.
     */
    directory[PHYSICAL_WINDOW_INDEX] =
        window_table_address |
        PAGE_PRESENT |
        PAGE_WRITABLE;

    page_directory = directory;
    page_directory_physical = directory_address;

    kernel_page_directory = directory;

    kernel_address_space.directory = directory;
    kernel_address_space.physical_directory = directory_address;
    active_address_space = &kernel_address_space;

    __asm__ volatile (
        "mov %0, %%cr3"
        :
        : "r"(page_directory_physical)
        : "memory"
    );

    uint32_t cr0;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));

    cr0 |= 0x80000000U;

    __asm__ volatile (
        "mov %0, %%cr0"
        :
        : "r"(cr0)
        : "memory"
    );

    return 0;
}

int vmm_map_page(uint32_t virtual_address,
                 uint32_t physical_address,
                 uint32_t flags)
{
    if (!page_directory)
        return -1;

    if ((virtual_address & (PAGE_SIZE - 1U)) ||
        (physical_address & (PAGE_SIZE - 1U)))
        return -1;

    if ((flags & PAGE_USER) &&
        (virtual_address < IDENTITY_LIMIT ||
         virtual_address >= 0xC0000000U))
        return -1;

    uint32_t directory_index = virtual_address >> 22;
    uint32_t table_index = (virtual_address >> 12) & 0x3FFU;

    uint32_t *table;

    if (!(page_directory[directory_index] & PAGE_PRESENT))
    {
        uint32_t table_address = allocate_low_page();

        if (!table_address)
            return -1;

        table = (uint32_t *)(uintptr_t)table_address;
        clear_page(table);

        page_directory[directory_index] =
            table_address |
            PAGE_PRESENT |
            PAGE_WRITABLE |
            (flags & PAGE_USER);
    }
    else
    {
        uint32_t table_address =
            page_directory[directory_index] & PAGE_MASK;

        table = (uint32_t *)(uintptr_t)table_address;

        if (flags & PAGE_USER)
            page_directory[directory_index] |= PAGE_USER;
    }

    table[table_index] =
        (physical_address & PAGE_MASK) |
        (flags & 0xFFFU) |
        PAGE_PRESENT;

    invalidate_page(virtual_address);
    return 0;
}

void vmm_unmap_page(uint32_t virtual_address)
{
    if (!page_directory ||
        (virtual_address & (PAGE_SIZE - 1U)))
        return;

    uint32_t directory_index = virtual_address >> 22;
    uint32_t table_index = (virtual_address >> 12) & 0x3FFU;

    if (!(page_directory[directory_index] & PAGE_PRESENT))
        return;

    uint32_t table_address =
        page_directory[directory_index] & PAGE_MASK;

    uint32_t *table = (uint32_t *)(uintptr_t)table_address;

    table[table_index] = 0;
    invalidate_page(virtual_address);
}

/*
 * Read arbitrary physical memory through the shared temporary window.
 * Handles reads crossing physical page boundaries.
 */
int vmm_read_physical(uint32_t physical_address,
                      void *destination,
                      uint32_t length)
{
    if (!destination && length != 0)
        return -1;

    if (!page_directory || !physical_window_table)
        return -1;

    if ((uint64_t)physical_address + length > 0x100000000ULL)
        return -1;

    uint8_t *output = (uint8_t *)destination;

    while (length != 0)
    {
        uint32_t physical_page = physical_address & PAGE_MASK;
        uint32_t offset = physical_address & (PAGE_SIZE - 1U);
        uint32_t chunk = PAGE_SIZE - offset;

        if (chunk > length)
            chunk = length;

        if (physical_window_table[1023] & PAGE_PRESENT)
            return -1;

        physical_window_table[1023] =
            physical_page |
            PAGE_PRESENT |
            PAGE_WRITABLE;

        invalidate_page(PHYSICAL_WINDOW);

        const volatile uint8_t *input =
            (const volatile uint8_t *)(uintptr_t)
            (PHYSICAL_WINDOW + offset);

        for (uint32_t i = 0; i < chunk; i++)
            output[i] = input[i];

        physical_window_table[1023] = 0;
        invalidate_page(PHYSICAL_WINDOW);

        physical_address += chunk;
        output += chunk;
        length -= chunk;
    }

    return 0;
}

int vmm_user_range_valid(uint32_t address, uint32_t length)
{
    if (length == 0)
        return 1;

    if (address < IDENTITY_LIMIT ||
        address >= 0xC0000000U ||
        length - 1U > 0xFFFFFFFFU - address)
        return 0;

    uint32_t end = address + length - 1U;

    if (end >= 0xC0000000U || !page_directory)
        return 0;

    uint32_t current = address & PAGE_MASK;

    for (;;)
    {
        uint32_t directory_index = current >> 22;
        uint32_t table_index = (current >> 12) & 0x3FFU;

        uint32_t pde = page_directory[directory_index];

        if (!(pde & PAGE_PRESENT) || !(pde & PAGE_USER))
            return 0;

        uint32_t *table =
            (uint32_t *)(uintptr_t)(pde & PAGE_MASK);

        uint32_t pte = table[table_index];

        if (!(pte & PAGE_PRESENT) || !(pte & PAGE_USER))
            return 0;

        if (current == (end & PAGE_MASK))
            break;

        current += PAGE_SIZE;
    }

    return 1;
}

int vmm_address_space_create(vmm_address_space_t *space)
{
    if (!space || !kernel_page_directory)
        return -1;

    uint32_t physical = allocate_low_page();

    if (!physical)
        return -1;

    uint32_t *directory = (uint32_t *)(uintptr_t)physical;
    clear_page(directory);

    directory[0] = kernel_page_directory[0];

    for (uint32_t i = 768; i < PAGE_ENTRIES; i++)
        directory[i] = kernel_page_directory[i];

    space->directory = directory;
    space->physical_directory = physical;

    return 0;
}

void vmm_address_space_destroy(vmm_address_space_t *space)
{
    if (!space || !space->directory ||
        space == &kernel_address_space ||
        space == active_address_space)
        return;

    for (uint32_t i = 1; i < 768; i++)
    {
        uint32_t entry = space->directory[i];

        if (!(entry & PAGE_PRESENT))
            continue;

        uint32_t *table =
            (uint32_t *)(uintptr_t)(entry & PAGE_MASK);

        for (uint32_t j = 0; j < PAGE_ENTRIES; j++)
        {
            uint32_t page = table[j];

            if ((page & PAGE_PRESENT) && (page & PAGE_USER))
                pmm_free_page(page & PAGE_MASK);
        }

        pmm_free_page(entry & PAGE_MASK);
        space->directory[i] = 0;
    }

    pmm_free_page(space->physical_directory);
    space->directory = 0;
    space->physical_directory = 0;
}

int vmm_address_space_switch(vmm_address_space_t *space)
{
    if (!space || !space->directory ||
        !space->physical_directory)
        return -1;

    page_directory = space->directory;
    page_directory_physical = space->physical_directory;
    active_address_space = space;

    __asm__ volatile (
        "mov %0, %%cr3"
        :
        : "r"(page_directory_physical)
        : "memory"
    );

    return 0;
}

vmm_address_space_t *vmm_address_space_current(void)
{
    return active_address_space;
}
