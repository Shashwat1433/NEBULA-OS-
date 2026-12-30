#ifndef NEBULA_VFS_H
#define NEBULA_VFS_H

#include <stdint.h>

#define VFS_NAME_SIZE 64

typedef struct
{
    char name[VFS_NAME_SIZE];
    uint32_t size;
    int writable;
} vfs_file_info_t;

int vfs_initialize(void);
int vfs_create(const char *name);
int vfs_write(const char *name, const void *data, uint32_t length);
int vfs_append(const char *name, const void *data, uint32_t length);
int vfs_read(const char *name, uint32_t offset,
             void *destination, uint32_t length);
int vfs_delete(const char *name);
uint32_t vfs_file_count(void);
int vfs_file_get(uint32_t index, vfs_file_info_t *info);

#endif
