#ifndef NEBULA_PMM_H
#define NEBULA_PMM_H

#include <stdint.h>

#define PAGE_SIZE 4096

void pmm_init(uint32_t multiboot_info_address);

uint32_t pmm_alloc_page(void);
void pmm_free_page(uint32_t address);

uint32_t pmm_get_free_pages(void);

#endif
