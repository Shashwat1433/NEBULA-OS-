
#include "include/pmm.h"
#include "include/multiboot.h"

#define MAX_MEMORY  (128 * 1024 * 1024)
#define MAX_PAGES   (MAX_MEMORY / PAGE_SIZE)
#define BITMAP_SIZE (MAX_PAGES / 8)

#define MULTIBOOT_INFO_MEMORY_MAP (1 << 6)

extern uint8_t __kernel_start;
extern uint8_t __kernel_end;

/* 1 = occupied, 0 = free */
static uint8_t used_bitmap[BITMAP_SIZE];

/* 1 = allocated by PMM, 0 = not allocated */
static uint8_t allocated_bitmap[BITMAP_SIZE];

static uint32_t free_pages = 0;

static void set_used(uint32_t page)
{
    uint32_t byte = page / 8;
    uint8_t bit = 1 << (page % 8);

    if (!(used_bitmap[byte] & bit))
    {
        used_bitmap[byte] |= bit;
        free_pages--;
    }
}

static void set_free(uint32_t page)
{
    uint32_t byte = page / 8;
    uint8_t bit = 1 << (page % 8);

    if (used_bitmap[byte] & bit)
    {
        used_bitmap[byte] &= ~bit;
        free_pages++;
    }
}

static int is_used(uint32_t page)
{
    return (used_bitmap[page / 8] & (1 << (page % 8))) != 0;
}

static void reserve_region(uint64_t start, uint64_t length)
{
    if (length == 0 || start >= MAX_MEMORY)
        return;

    uint64_t end = start + length;

    if (end < start || end > MAX_MEMORY)
        end = MAX_MEMORY;

    uint32_t first_page = (uint32_t)(start / PAGE_SIZE);
    uint32_t last_page = (uint32_t)((end + PAGE_SIZE - 1) / PAGE_SIZE);

    if (last_page > MAX_PAGES)
        last_page = MAX_PAGES;

    for (uint32_t page = first_page; page < last_page; page++)
    {
        set_used(page);
    }
}

static void release_available_region(uint64_t start, uint64_t length)
{
    if (length == 0 || start >= MAX_MEMORY)
        return;

    uint64_t end = start + length;

    if (end < start || end > MAX_MEMORY)
        end = MAX_MEMORY;

    /* Only release complete 4 KB pages. */
    uint64_t aligned_start =
        (start + PAGE_SIZE - 1) & ~((uint64_t)PAGE_SIZE - 1);

    uint64_t aligned_end =
        end & ~((uint64_t)PAGE_SIZE - 1);

    if (aligned_start >= aligned_end)
        return;

    uint32_t first_page = (uint32_t)(aligned_start / PAGE_SIZE);
    uint32_t last_page = (uint32_t)(aligned_end / PAGE_SIZE);

    for (uint32_t page = first_page; page < last_page; page++)
    {
        set_free(page);
    }
}

void pmm_init(uint32_t multiboot_info_address)
{
    free_pages = 0;

    /* Initially mark every page as occupied. */
    for (uint32_t i = 0; i < BITMAP_SIZE; i++)
    {
        used_bitmap[i] = 0xFF;
        allocated_bitmap[i] = 0;
    }

    struct multiboot_info *info =
        (struct multiboot_info *)(uintptr_t)multiboot_info_address;

    if (multiboot_info_address == 0)
        return;

    if (!(info->flags & MULTIBOOT_INFO_MEMORY_MAP))
        return;

    uint32_t offset = 0;

    while (offset < info->mmap_length)
    {
        struct multiboot_mmap_entry *entry =
            (struct multiboot_mmap_entry *)
            (uintptr_t)(info->mmap_addr + offset);

        /* A Multiboot v1 memory-map entry has at least 20 payload bytes. */
        if (entry->size < 20)
            break;

        uint32_t step = entry->size + sizeof(entry->size);

        if (step > info->mmap_length - offset)
            break;

        if (entry->type == 1)
        {
            release_available_region(entry->addr, entry->len);
        }

        offset += step;
    }

    /* Keep low memory and the kernel reserved. */
    reserve_region(0, 0x100000);

    reserve_region(
        (uintptr_t)&__kernel_start,
        (uintptr_t)&__kernel_end - (uintptr_t)&__kernel_start
    );

    /* Reserve the Multiboot information structure and memory map. */
    reserve_region(
        multiboot_info_address,
        sizeof(struct multiboot_info)
    );

    reserve_region(info->mmap_addr, info->mmap_length);
}

uint32_t pmm_alloc_page(void)
{
    for (uint32_t page = 0; page < MAX_PAGES; page++)
    {
        if (!is_used(page))
        {
            uint32_t byte = page / 8;
            uint8_t bit = 1 << (page % 8);

            set_used(page);
            allocated_bitmap[byte] |= bit;

            return page * PAGE_SIZE;
        }
    }

    return 0;
}

void pmm_free_page(uint32_t address)
{
    if (address == 0 || address % PAGE_SIZE != 0)
        return;

    uint32_t page = address / PAGE_SIZE;

    if (page >= MAX_PAGES)
        return;

    uint32_t byte = page / 8;
    uint8_t bit = 1 << (page % 8);

    /* Only free pages previously allocated by pmm_alloc_page(). */
    if (allocated_bitmap[byte] & bit)
    {
        allocated_bitmap[byte] &= ~bit;
        set_free(page);
    }
}

uint32_t pmm_get_free_pages(void)
{
    return free_pages;
}
