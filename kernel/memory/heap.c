#include <stdint.h>
#include "../include/heap.h"
#include "../include/pmm.h"
#include "../include/vmm.h"
#include "../include/mutex.h"

#define HEAP_START 0xD0000000U
#define HEAP_PAGES 16U
#define HEAP_SIZE (HEAP_PAGES * PAGE_SIZE)

typedef struct __attribute__((aligned(8))) heap_block
{
    uint32_t size;
    uint32_t free;
    struct heap_block *next;
} heap_block_t;

static heap_block_t *first_block = 0;
static uint32_t physical_pages[HEAP_PAGES];
static int heap_ready = 0;
static mutex_t heap_mutex;

static uint32_t align8(uint32_t size)
{
    return (size + 7U) & ~7U;
}

int heap_initialize(void)
{
    if (heap_ready)
        return 0;

    uint32_t mapped = 0;

    for (uint32_t i = 0; i < HEAP_PAGES; i++)
    {
        uint32_t physical = pmm_alloc_page();

        if (physical == 0)
            goto failure;

        uint32_t virtual_address = HEAP_START + i * PAGE_SIZE;

        if (vmm_map_page(virtual_address, physical,
                         VMM_PAGE_WRITABLE) != 0)
        {
            pmm_free_page(physical);
            goto failure;
        }

        physical_pages[i] = physical;
        mapped++;
    }

    first_block = (heap_block_t *)(uintptr_t)HEAP_START;
    first_block->size = HEAP_SIZE - sizeof(heap_block_t);
    first_block->free = 1;
    first_block->next = 0;

    mutex_initialize(&heap_mutex);
    heap_ready = 1;
    return 0;

failure:
    for (uint32_t i = 0; i < mapped; i++)
    {
        vmm_unmap_page(HEAP_START + i * PAGE_SIZE);
        pmm_free_page(physical_pages[i]);
        physical_pages[i] = 0;
    }

    return -1;
}

void *kmalloc(uint32_t size)
{
    if (!heap_ready || size == 0 || size > UINT32_MAX - 7U)
        return 0;

    size = align8(size);
    mutex_lock(&heap_mutex);

    heap_block_t *block = first_block;

    while (block)
    {
        if (block->free && block->size >= size)
        {
            if (block->size - size >= sizeof(heap_block_t) + 8U)
            {
                heap_block_t *new_block =
                    (heap_block_t *)((uintptr_t)(block + 1) + size);

                new_block->size =
                    block->size - size - sizeof(heap_block_t);
                new_block->free = 1;
                new_block->next = block->next;

                block->next = new_block;
                block->size = size;
            }

            block->free = 0;
            void *result = (void *)(block + 1);

            mutex_unlock(&heap_mutex);
            return result;
        }

        block = block->next;
    }

    mutex_unlock(&heap_mutex);
    return 0;
}

void kfree(void *pointer)
{
    if (!heap_ready || pointer == 0)
        return;

    mutex_lock(&heap_mutex);

    heap_block_t *block = first_block;

    while (block)
    {
        if ((void *)(block + 1) == pointer)
        {
            if (block->free)
            {
                mutex_unlock(&heap_mutex);
                return;
            }

            block->free = 1;

            heap_block_t *current = first_block;

            while (current && current->next)
            {
                if (current->free && current->next->free)
                {
                    current->size += sizeof(heap_block_t)
                                   + current->next->size;
                    current->next = current->next->next;
                }
                else
                {
                    current = current->next;
                }
            }

            mutex_unlock(&heap_mutex);
            return;
        }

        block = block->next;
    }

    mutex_unlock(&heap_mutex);
}
