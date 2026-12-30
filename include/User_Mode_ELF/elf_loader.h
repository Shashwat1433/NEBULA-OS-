#ifndef NEBULA_ELF_LOADER_H
#define NEBULA_ELF_LOADER_H

#include <stdint.h>

void elf_loader_capture(uint32_t magic, uint32_t mbi_address);
void elf_loader_list(void);
int elf_loader_execute(const char *module_name);

#endif
