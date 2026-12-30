#include <stdint.h>

#include "vfs.h"
#include "initrd.h"
#include "ramfs.h"

static int initialized;

static int ramfs_contains(const char *name)
{
    ramfs_file_info_t info;

    for (uint32_t i = 0; i < ramfs_file_count(); i++)
    {
        if (ramfs_file_get(i, &info) != 0)
            continue;

        uint32_t j = 0;
        while (info.name[j] && name[j] &&
               info.name[j] == name[j])
            j++;

        if (info.name[j] == '\0' && name[j] == '\0')
            return 1;
    }

    return 0;
}

static void copy_name(char *destination, const char *source)
{
    uint32_t i = 0;

    while (i < VFS_NAME_SIZE - 1 && source[i])
    {
        destination[i] = source[i];
        i++;
    }

    destination[i] = '\0';
}

int vfs_initialize(void)
{
    initialized = 0;

    if (initrd_initialize() != 0)
        return -1;

    if (ramfs_initialize() != 0)
        return -1;

    initialized = 1;
    return 0;
}

int vfs_create(const char *name)
{
    if (!initialized || !name)
        return -1;

    return ramfs_create(name);
}

int vfs_write(const char *name, const void *data, uint32_t length)
{
    if (!initialized || !name)
        return -1;

    return ramfs_write(name, data, length);
}

int vfs_append(const char *name, const void *data, uint32_t length)
{
    if (!initialized || !name || (!data && length))
        return -1;

    if (!ramfs_contains(name))
    {
        initrd_file_info_t info;
        uint8_t original[RAMFS_MAX_FILE_SIZE];

        for (uint32_t i = 0; i < initrd_file_count(); i++)
        {
            if (initrd_file_get(i, &info) != 0)
                continue;

            uint32_t j = 0;
            while (info.name[j] && name[j] &&
                   info.name[j] == name[j])
                j++;

            if (info.name[j] != '\0' || name[j] != '\0')
                continue;

            if (info.size > RAMFS_MAX_FILE_SIZE)
                return -1;

            if (initrd_file_read(name, 0, original, info.size) != 0)
                return -1;

            if (ramfs_write(name, original, info.size) != 0)
                return -1;

            break;
        }
    }

    return ramfs_append(name, data, length);
}

int vfs_read(const char *name, uint32_t offset,
             void *destination, uint32_t length)
{
    if (!initialized || !name)
        return -1;

    if (ramfs_contains(name))
        return ramfs_read(name, offset, destination, length);

    return initrd_file_read(name, offset, destination, length);
}

int vfs_delete(const char *name)
{
    if (!initialized || !name)
        return -1;

    if (!ramfs_contains(name))
        return -1;

    return ramfs_delete(name);
}

uint32_t vfs_file_count(void)
{
    if (!initialized)
        return 0;

    uint32_t count = ramfs_file_count();
    initrd_file_info_t info;

    for (uint32_t i = 0; i < initrd_file_count(); i++)
    {
        if (initrd_file_get(i, &info) != 0)
            continue;

        if (!ramfs_contains(info.name))
            count++;
    }

    return count;
}

int vfs_file_get(uint32_t index, vfs_file_info_t *info)
{
    if (!initialized || !info)
        return -1;

    uint32_t current = 0;
    ramfs_file_info_t ram_info;
    initrd_file_info_t init_info;

    for (uint32_t i = 0; i < ramfs_file_count(); i++)
    {
        if (ramfs_file_get(i, &ram_info) != 0)
            continue;

        if (current == index)
        {
            copy_name(info->name, ram_info.name);
            info->size = ram_info.size;
            info->writable = 1;
            return 0;
        }

        current++;
    }

    for (uint32_t i = 0; i < initrd_file_count(); i++)
    {
        if (initrd_file_get(i, &init_info) != 0)
            continue;

        if (ramfs_contains(init_info.name))
            continue;

        if (current == index)
        {
            copy_name(info->name, init_info.name);
            info->size = init_info.size;
            info->writable = 0;
            return 0;
        }

        current++;
    }

    return -1;
}
