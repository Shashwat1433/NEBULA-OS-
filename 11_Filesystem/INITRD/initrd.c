#include <stdint.h>
#include <stddef.h>

#include "multiboot.h"
#include "initrd.h"
#include "vmm.h"

#define INITRD_MAGIC 0x3152494Eu
#define INITRD_VERSION 1u

typedef struct __attribute__((packed))
{
    uint32_t magic;
    uint32_t version;
    uint32_t file_count;
    uint32_t directory_offset;
} initrd_header_t;

typedef struct __attribute__((packed))
{
    char name[INITRD_NAME_SIZE];
    uint32_t offset;
    uint32_t size;
} initrd_entry_t;

static uint32_t module_start;
static uint32_t module_size;
static uint32_t file_count;
static initrd_entry_t entries[INITRD_MAX_FILES];
static int captured;
static int initialized;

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

static int name_valid(const char *name)
{
    uint32_t i;

    for (i = 0; i < INITRD_NAME_SIZE; i++)
    {
        if (name[i] == '\0')
            return i != 0;
    }

    return 0;
}

void initrd_capture(uint32_t magic, uint32_t mbi_address)
{
    captured = 0;
    initialized = 0;
    module_start = 0;
    module_size = 0;
    file_count = 0;

    if (magic != MULTIBOOT_BOOTLOADER_MAGIC || !mbi_address)
        return;

    multiboot_info_t *info =
        (multiboot_info_t *)(uintptr_t)mbi_address;

    if (!(info->flags & MULTIBOOT_INFO_MODS) ||
        !info->mods_addr || !info->mods_count)
        return;

    multiboot_module_t *modules =
        (multiboot_module_t *)(uintptr_t)info->mods_addr;

    for (uint32_t i = 0; i < info->mods_count; i++)
    {
        if (modules[i].mod_end <= modules[i].mod_start)
            continue;

        const char *name = modules[i].string
            ? (const char *)(uintptr_t)modules[i].string
            : 0;

        if (!string_equal(name, "initrd.img"))
            continue;

        module_start = modules[i].mod_start;
        module_size = modules[i].mod_end - modules[i].mod_start;
        captured = 1;
        return;
    }
}

int initrd_initialize(void)
{
    initrd_header_t header;
    uint32_t directory_size;
    uint32_t directory_end;

    initialized = 0;
    file_count = 0;

    if (!captured || module_size < sizeof(header))
        return -1;

    if (vmm_read_physical(module_start, &header, sizeof(header)) != 0)
        return -1;

    if (header.magic != INITRD_MAGIC ||
        header.version != INITRD_VERSION ||
        header.file_count > INITRD_MAX_FILES)
        return -1;

    if (header.directory_offset < sizeof(header))
        return -1;

    directory_size = header.file_count * sizeof(initrd_entry_t);

    if (header.directory_offset > module_size ||
        directory_size > module_size - header.directory_offset)
        return -1;

    directory_end = header.directory_offset + directory_size;

    if (directory_size &&
        vmm_read_physical(
            module_start + header.directory_offset,
            entries,
            directory_size) != 0)
        return -1;

    for (uint32_t i = 0; i < header.file_count; i++)
    {
        if (!name_valid(entries[i].name))
            return -1;

        if (entries[i].offset < directory_end ||
            entries[i].offset > module_size ||
            entries[i].size > module_size - entries[i].offset)
            return -1;

        for (uint32_t j = 0; j < i; j++)
        {
            if (string_equal(entries[i].name, entries[j].name))
                return -1;

            if (entries[i].size != 0 && entries[j].size != 0)
            {
                uint32_t i_end = entries[i].offset + entries[i].size;
                uint32_t j_end = entries[j].offset + entries[j].size;

                if (entries[i].offset < j_end &&
                    entries[j].offset < i_end)
                    return -1;
            }
        }
    }

    file_count = header.file_count;
    initialized = 1;
    return 0;
}

uint32_t initrd_file_count(void)
{
    return initialized ? file_count : 0;
}

int initrd_file_get(uint32_t index, initrd_file_info_t *info)
{
    if (!initialized || !info || index >= file_count)
        return -1;

    for (uint32_t i = 0; i < INITRD_NAME_SIZE; i++)
        info->name[i] = entries[index].name[i];

    info->size = entries[index].size;
    return 0;
}

int initrd_file_read(const char *name, uint32_t offset,
                     void *destination, uint32_t length)
{
    if (!initialized || !name || (!destination && length))
        return -1;

    for (uint32_t i = 0; i < file_count; i++)
    {
        if (!string_equal(name, entries[i].name))
            continue;

        if (offset > entries[i].size ||
            length > entries[i].size - offset)
            return -1;

        if (length == 0)
            return 0;

        return vmm_read_physical(
            module_start + entries[i].offset + offset,
            destination,
            length);
    }

    return -1;
}
