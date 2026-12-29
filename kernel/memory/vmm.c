
#include <stdint.h>

#include "../include/vmm.h"

/* Each page directory and page table has 1024 entries. */
#define PAGE_ENTRIES 1024

/* First 4 MB of physical memory. */
#define IDENTITY_LIMIT 0x00400000

/* Page table flags. */
#define PAGE_PRESENT  0x001
#define PAGE_WRITABLE 0x002
#define PAGE_USER     0x004

/* Remove the lower 12 address bits. */
#define PAGE_MASK 0xFFFFF000

/* Page Directory pointer and physical address. */
static uint32_t *page_directory = 0;
static uint32_t page_directory_physical = 0;

static uint32_t *kernel_page_directory = 0;
static uint32_t kernel_page_directory_physical = 0;
static vmm_address_space_t kernel_address_space = {0, 0};
static vmm_address_space_t *active_address_space = 0;


/* Clear all 1024 entries of a page. */
static void clear_page(uint32_t *page)
{
    for (uint32_t i = 0; i < PAGE_ENTRIES; i++)
    {
        page[i] = 0;
    }
}


/*
 * Allocate a page for paging structures.
 * Keep it below 4 MB so it remains identity-mapped.
 */
static uint32_t allocate_low_page(void)
{
    uint32_t address = pmm_alloc_page();

    if (address == 0 || address >= IDENTITY_LIMIT)
    {
        if (address != 0)
        {
            pmm_free_page(address);
        }

        return 0;
    }

    return address;
}


/* Invalidate a virtual address in the TLB if paging is active. */
static void invalidate_page(uint32_t address)
{
    uint32_t cr0;

    __asm__ volatile (
        "mov %%cr0, %0"
        : "=r"(cr0)
    );

    if (cr0 & 0x80000000)
    {
        __asm__ volatile (
            "invlpg (%0)"
            :
            : "r"((uintptr_t)address)
            : "memory"
        );
    }
}


/*
 * Initialize paging.
 *
 * Identity-map physical memory from 4 KB to 4 MB.
 * Virtual address zero remains unmapped.
 */
int vmm_initialize(void)
{
    /* Already initialized. */
    if (page_directory != 0)
    {
        return 0;
    }

    /* Allocate Page Directory. */
    uint32_t directory_address = allocate_low_page();

    if (directory_address == 0)
    {
        return -1;
    }

    /* Allocate first Page Table. */
    uint32_t table_address = allocate_low_page();

    if (table_address == 0)
    {
        pmm_free_page(directory_address);
        return -1;
    }

    /* Convert physical addresses into pointers.
       This works because these pages are below 4 MB. */
    uint32_t *directory =
        (uint32_t *)(uintptr_t)directory_address;

    uint32_t *table =
        (uint32_t *)(uintptr_t)table_address;

    /* Clear both paging structures. */
    clear_page(directory);
    clear_page(table);

    /*
     * Identity mapping:
     *
     * Virtual address = Physical address.
     *
     * Page 0 is intentionally left unmapped.
     */
    for (uint32_t i = 1; i < PAGE_ENTRIES; i++)
    {
        table[i] =
            (i * PAGE_SIZE) |
            PAGE_PRESENT |
            PAGE_WRITABLE;
    }

    /* Connect Page Table to Page Directory entry 0. */
    directory[0] =
        table_address |
        PAGE_PRESENT |
        PAGE_WRITABLE;

    /* Save the Page Directory information. */
    page_directory = directory;
    page_directory_physical = directory_address;

    kernel_page_directory = directory;
    kernel_page_directory_physical = directory_address;
    kernel_address_space.directory = directory;
    kernel_address_space.physical_directory = directory_address;
    active_address_space = &kernel_address_space;

    /* Load Page Directory physical address into CR3. */
    __asm__ volatile (
        "mov %0, %%cr3"
        :
        : "r"(page_directory_physical)
        : "memory"
    );

    /* Read CR0 register. */
    uint32_t cr0;

    __asm__ volatile (
        "mov %%cr0, %0"
        : "=r"(cr0)
    );

    /* Enable paging: set CR0 bit 31. */
    cr0 |= 0x80000000;

    /* Write updated value back to CR0. */
    __asm__ volatile (
        "mov %0, %%cr0"
        :
        : "r"(cr0)
        : "memory"
    );

    /* Initialization successful. */
    return 0;
}


/*
 * Map one virtual page to one physical page.
 *
 * Returns:
 *  0  = Success
 * -1  = Failure
 */
int vmm_map_page(
    uint32_t virtual_address,
    uint32_t physical_address,
    uint32_t flags
)
{
    if (page_directory == 0)
    {
        return -1;
    }

    /* Both addresses must be 4 KB aligned. */
    if ((virtual_address % PAGE_SIZE) != 0 ||
        (physical_address % PAGE_SIZE) != 0)
    {
        return -1;
    }

    if ((flags & PAGE_USER) &&
        (virtual_address < IDENTITY_LIMIT ||
         virtual_address >= 0xC0000000U))
    {
        return -1;
    }

    /* Extract Page Directory and Page Table indexes. */
    uint32_t directory_index =
        virtual_address >> 22;

    uint32_t table_index =
        (virtual_address >> 12) & 0x3FF;

    uint32_t *table;

    /* Check whether the Page Table already exists. */
    if (!(page_directory[directory_index] & PAGE_PRESENT))
    {
        /* Allocate a new Page Table. */
        uint32_t table_address = allocate_low_page();

        if (table_address == 0)
        {
            return -1;
        }

        table = (uint32_t *)(uintptr_t)table_address;

        clear_page(table);

        /* Add Page Table to Page Directory. */
        page_directory[directory_index] =
            table_address |
            PAGE_PRESENT |
            PAGE_WRITABLE |
            (flags & PAGE_USER);
    }
    else
    {
        /* Get the existing Page Table. */
        uint32_t table_address =
            page_directory[directory_index] & PAGE_MASK;

        table = (uint32_t *)(uintptr_t)table_address;

        /* Enable user access if requested. */
        if (flags & PAGE_USER)
        {
            page_directory[directory_index] |= PAGE_USER;
        }
    }

    /* Create the actual Page Table Entry. */
    table[table_index] =
        (physical_address & PAGE_MASK) |
        (flags & 0xFFF) |
        PAGE_PRESENT;

    /* Refresh the corresponding TLB entry. */
    invalidate_page(virtual_address);

    return 0;
}


/*
 * Remove a virtual-to-physical mapping.
 *
 * This does not free the physical page.
 */
void vmm_unmap_page(uint32_t virtual_address)
{
    if (page_directory == 0)
    {
        return;
    }

    /* Address must be 4 KB aligned. */
    if ((virtual_address % PAGE_SIZE) != 0)
    {
        return;
    }

    uint32_t directory_index =
        virtual_address >> 22;

    uint32_t table_index =
        (virtual_address >> 12) & 0x3FF;

    /* Check whether Page Table exists. */
    if (!(page_directory[directory_index] & PAGE_PRESENT))
    {
        return;
    }

    uint32_t table_address =
        page_directory[directory_index] & PAGE_MASK;

    uint32_t *table =
        (uint32_t *)(uintptr_t)table_address;

    /* Remove the mapping. */
    table[table_index] = 0;

    /* Refresh TLB. */
    invalidate_page(virtual_address);
}



/* Validate that an entire memory range belongs to user-accessible pages. */
int vmm_user_range_valid(uint32_t address, uint32_t length)
{
    if (length == 0)
        return 1;

    if (address < IDENTITY_LIMIT ||
        address >= 0xC0000000U ||
        length - 1 > 0xFFFFFFFFU - address)
        return 0;

    uint32_t end = address + length - 1;

    if (end >= 0xC0000000U || !page_directory)
        return 0;

    uint32_t current = address & PAGE_MASK;

    for (;;)
    {
        uint32_t directory_index = current >> 22;
        uint32_t table_index = (current >> 12) & 0x3FF;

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

/* Address-space management. */
int vmm_address_space_create(vmm_address_space_t *space)
{
    if (!space || !kernel_page_directory)
        return -1;

    uint32_t physical = allocate_low_page();
    if (!physical)
        return -1;

    uint32_t *directory = (uint32_t *)(uintptr_t)physical;
    clear_page(directory);

    /* Keep kernel identity mapping and kernel virtual mappings shared. */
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

    /* Free only user-space page tables, not mapped physical data. */
    for (uint32_t i = 1; i < 768; i++)
    {
        uint32_t entry = space->directory[i];

        if (entry & PAGE_PRESENT)
            pmm_free_page(entry & PAGE_MASK);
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
