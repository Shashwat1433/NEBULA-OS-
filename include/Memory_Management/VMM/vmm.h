#ifndef NEBULA_VMM_H
#define NEBULA_VMM_H

#include <stdint.h>
#include "pmm.h"

#define VMM_PAGE_WRITABLE 0x002
#define VMM_PAGE_USER     0x004

typedef struct
{
    uint32_t *directory;
    uint32_t physical_directory;
} vmm_address_space_t;

int vmm_initialize(void);

int vmm_map_page(uint32_t virtual_address,
                 uint32_t physical_address,
                 uint32_t flags);

void vmm_unmap_page(uint32_t virtual_address);

int vmm_read_physical(uint32_t physical_address,
                      void *destination,
                      uint32_t length);

int vmm_address_space_create(vmm_address_space_t *space);
void vmm_address_space_destroy(vmm_address_space_t *space);
int vmm_address_space_switch(vmm_address_space_t *space);
vmm_address_space_t *vmm_address_space_current(void);
int vmm_user_range_valid(uint32_t address, uint32_t length);

#endif
