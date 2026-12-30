#ifndef NEBULA_INITRD_H
#define NEBULA_INITRD_H

#include <stdint.h>

#define INITRD_MAX_FILES 64
#define INITRD_NAME_SIZE 48

typedef struct
{
    char name[INITRD_NAME_SIZE];
    uint32_t size;
} initrd_file_info_t;

void initrd_capture(uint32_t magic, uint32_t mbi_address);
int initrd_initialize(void);
uint32_t initrd_file_count(void);
int initrd_file_get(uint32_t index, initrd_file_info_t *info);
int initrd_file_read(const char *name, uint32_t offset,
                     void *destination, uint32_t length);

#endif
