
#ifndef NEBULA_VMM_H
#define NEBULA_VMM_H

#include <stdint.h>

#include "pmm.h"
#define VMM_PAGE_WRITABLE 0x002
int vmm_initialize(void);

int vmm_map_page(
    uint32_t virtual_address,
    uint32_t physical_address,
    uint32_t flags
);

void vmm_unmap_page(uint32_t virtual_address);

#endif

