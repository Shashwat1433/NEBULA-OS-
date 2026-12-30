#ifndef NEBULA_PMM_TEST_H
#define NEBULA_PMM_TEST_H

#include <stdint.h>
#include "pmm.h"

int pmm_selftest(uint32_t magic, const multiboot_info_t *mbi,
                 phys_addr_t kernel_start, phys_addr_t kernel_end);

#endif
