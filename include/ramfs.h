#ifndef NEBULA_RAMFS_H
#define NEBULA_RAMFS_H

#include <stdint.h>

#define RAMFS_MAX_FILES 16
#define RAMFS_MAX_FILE_SIZE 2048
#define RAMFS_NAME_SIZE 64

typedef struct
{
    char name[RAMFS_NAME_SIZE];
    uint32_t size;
} ramfs_file_info_t;

int ramfs_initialize(void);
int ramfs_create(const char *name);
int ramfs_write(const char *name, const void *data, uint32_t length);
int ramfs_append(const char *name, const void *data, uint32_t length);
int ramfs_read(const char *name, uint32_t offset,
               void *destination, uint32_t length);
int ramfs_delete(const char *name);
uint32_t ramfs_file_count(void);
int ramfs_file_get(uint32_t index, ramfs_file_info_t *info);

#endif
