#include <stdint.h>
#include <stddef.h>

#include "ramfs.h"
#include "heap.h"

typedef struct
{
    char name[RAMFS_NAME_SIZE];
    uint8_t *data;
    uint32_t size;
    int used;
} ramfs_entry_t;

static ramfs_entry_t files[RAMFS_MAX_FILES];
static uint32_t file_count;
static int initialized;

static uint32_t string_length(const char *s)
{
    uint32_t length = 0;

    if (!s)
        return 0;

    while (s[length])
        length++;

    return length;
}

static int string_equal(const char *a, const char *b)
{
    if (!a || !b)
        return 0;

    while (*a && *b)
    {
        if (*a != *b)
            return 0;

        a++;
        b++;
    }

    return *a == *b;
}

static int find_file(const char *name)
{
    for (uint32_t i = 0; i < RAMFS_MAX_FILES; i++)
    {
        if (files[i].used && string_equal(files[i].name, name))
            return (int)i;
    }

    return -1;
}

static int free_slot(void)
{
    for (uint32_t i = 0; i < RAMFS_MAX_FILES; i++)
    {
        if (!files[i].used)
            return (int)i;
    }

    return -1;
}

int ramfs_initialize(void)
{
    for (uint32_t i = 0; i < RAMFS_MAX_FILES; i++)
    {
        files[i].data = 0;
        files[i].size = 0;
        files[i].used = 0;
        files[i].name[0] = '\0';
    }

    file_count = 0;
    initialized = 1;
    return 0;
}

int ramfs_create(const char *name)
{
    uint32_t length;
    int slot;

    if (!initialized || !name)
        return -1;

    length = string_length(name);

    if (length == 0 || length >= RAMFS_NAME_SIZE)
        return -1;

    if (find_file(name) >= 0)
        return -1;

    slot = free_slot();

    if (slot < 0)
        return -1;

    uint8_t *data = (uint8_t *)kmalloc(RAMFS_MAX_FILE_SIZE);

    if (!data)
        return -1;

    for (uint32_t i = 0; i < length; i++)
        files[slot].name[i] = name[i];

    files[slot].name[length] = '\0';

    files[slot].data = data;
    files[slot].size = 0;
    files[slot].used = 1;
    file_count++;

    return 0;
}

int ramfs_write(const char *name, const void *data, uint32_t length)
{
    int index;

    if (!initialized || !name || (!data && length))
        return -1;

    if (length > RAMFS_MAX_FILE_SIZE)
        return -1;

    index = find_file(name);

    if (index < 0)
    {
        if (ramfs_create(name) != 0)
            return -1;

        index = find_file(name);
    }

    const uint8_t *source = (const uint8_t *)data;

    for (uint32_t i = 0; i < length; i++)
        files[index].data[i] = source[i];

    files[index].size = length;
    return 0;
}

int ramfs_append(const char *name, const void *data, uint32_t length)
{
    int index;

    if (!initialized || !name || (!data && length))
        return -1;

    index = find_file(name);

    if (index < 0)
        return ramfs_write(name, data, length);

    if (length > RAMFS_MAX_FILE_SIZE - files[index].size)
        return -1;

    const uint8_t *source = (const uint8_t *)data;
    uint32_t offset = files[index].size;

    for (uint32_t i = 0; i < length; i++)
        files[index].data[offset + i] = source[i];

    files[index].size += length;
    return 0;
}

int ramfs_read(const char *name, uint32_t offset,
               void *destination, uint32_t length)
{
    int index;

    if (!initialized || !name || (!destination && length))
        return -1;

    index = find_file(name);

    if (index < 0)
        return -1;

    if (offset > files[index].size ||
        length > files[index].size - offset)
        return -1;

    uint8_t *target = (uint8_t *)destination;

    for (uint32_t i = 0; i < length; i++)
        target[i] = files[index].data[offset + i];

    return 0;
}

int ramfs_delete(const char *name)
{
    int index;

    if (!initialized || !name)
        return -1;

    index = find_file(name);

    if (index < 0)
        return -1;

    kfree(files[index].data);

    files[index].data = 0;
    files[index].size = 0;
    files[index].used = 0;
    files[index].name[0] = '\0';

    file_count--;
    return 0;
}

uint32_t ramfs_file_count(void)
{
    return initialized ? file_count : 0;
}

int ramfs_file_get(uint32_t index, ramfs_file_info_t *info)
{
    if (!initialized || !info || index >= file_count)
        return -1;

    uint32_t current = 0;

    for (uint32_t i = 0; i < RAMFS_MAX_FILES; i++)
    {
        if (!files[i].used)
            continue;

        if (current == index)
        {
            for (uint32_t j = 0; j < RAMFS_NAME_SIZE; j++)
                info->name[j] = files[i].name[j];

            info->size = files[i].size;
            return 0;
        }

        current++;
    }

    return -1;
}
