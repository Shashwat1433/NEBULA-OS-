#include <stdint.h>
#include <stddef.h>

#include "elf_loader.h"
#include "multiboot.h"
#include "vmm.h"
#include "pmm.h"
#include "heap.h"
#include "process.h"
#include "terminal.h"
#include "panic.h"

#define ELF_MODULE_MAX 16
#define ELF_NAME_SIZE 32
#define ELF_PHDR_MAX 32

#define ELF_PT_LOAD 1
#define ELF_PF_X 1
#define ELF_PF_W 2
#define ELF_ET_EXEC 2
#define ELF_EM_386 3

#define USER_MIN 0x00400000U
#define USER_MAX 0xC0000000U

#define USER_STACK_TOP 0xBFFFF000U
#define USER_STACK_PAGES 4U

typedef struct
{
    uint32_t start;
    uint32_t end;
    char name[ELF_NAME_SIZE];
} elf_module_t;

typedef struct __attribute__((packed))
{
    unsigned char ident[16];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint32_t entry;
    uint32_t phoff;
    uint32_t shoff;
    uint32_t flags;
    uint16_t ehsize;
    uint16_t phentsize;
    uint16_t phnum;
    uint16_t shentsize;
    uint16_t shnum;
    uint16_t shstrndx;
} elf_header_t;

typedef struct __attribute__((packed))
{
    uint32_t type;
    uint32_t offset;
    uint32_t vaddr;
    uint32_t paddr;
    uint32_t filesz;
    uint32_t memsz;
    uint32_t flags;
    uint32_t align;
} elf_program_header_t;

static elf_module_t modules[ELF_MODULE_MAX];
static uint32_t module_count;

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

static int is_elf_module(const char *name)
{
    uint32_t length = 0;

    if (!name)
        return 0;

    while (name[length])
        length++;

    return length >= 4 &&
           name[length - 4] == '.' &&
           name[length - 3] == 'e' &&
           name[length - 2] == 'l' &&
           name[length - 1] == 'f';
}

static void copy_name(char *dest, const char *src)
{
    uint32_t i = 0;

    if (!src)
        src = "module";

    while (src[i] && i < ELF_NAME_SIZE - 1)
    {
        dest[i] = src[i];
        i++;
    }

    dest[i] = '\0';
}

static void print_number(uint32_t value)
{
    char buffer[11];
    uint32_t i = 0;

    if (!value)
    {
        terminal_putchar('0');
        return;
    }

    while (value)
    {
        buffer[i++] = '0' + value % 10;
        value /= 10;
    }

    while (i)
        terminal_putchar(buffer[--i]);
}

void elf_loader_capture(uint32_t magic, uint32_t mbi_address)
{
    module_count = 0;

    if (magic != MULTIBOOT_BOOTLOADER_MAGIC || !mbi_address)
        return;

    multiboot_info_t *info =
        (multiboot_info_t *)(uintptr_t)mbi_address;

    if (!(info->flags & MULTIBOOT_INFO_MODS) ||
        !info->mods_addr || !info->mods_count)
        return;

    uint32_t count = info->mods_count;

    if (count > ELF_MODULE_MAX)
        count = ELF_MODULE_MAX;

    multiboot_module_t *source =
        (multiboot_module_t *)(uintptr_t)info->mods_addr;

    for (uint32_t i = 0; i < count; i++)
    {
        if (source[i].mod_end <= source[i].mod_start)
            continue;

        const char *name = source[i].string
            ? (const char *)(uintptr_t)source[i].string
            : "module";

        if (!is_elf_module(name))
            continue;

        modules[module_count].start = source[i].mod_start;
        modules[module_count].end = source[i].mod_end;

        copy_name(modules[module_count].name, name);
        module_count++;
    }
}

void elf_loader_list(void)
{
    terminal_writestring("Available ELF modules:\n");

    if (!module_count)
    {
        terminal_writestring("No boot modules found.\n");
        return;
    }

    for (uint32_t i = 0; i < module_count; i++)
    {
        terminal_writestring("  ");
        terminal_writestring(modules[i].name);
        terminal_writestring(" (");
        print_number(modules[i].end - modules[i].start);
        terminal_writestring(" bytes)\n");
    }
}

static elf_module_t *find_module(const char *name)
{
    for (uint32_t i = 0; i < module_count; i++)
    {
        if (string_equal(modules[i].name, name))
            return &modules[i];
    }

    return 0;
}

static int read_module(
    elf_module_t *module,
    uint32_t offset,
    void *destination,
    uint32_t length)
{
    uint32_t size = module->end - module->start;

    if (offset > size || length > size - offset)
        return -1;

    if (module->start > 0xFFFFFFFFU - offset)
        return -1;

    return vmm_read_physical(
        module->start + offset,
        destination,
        length
    );
}

static int map_user_page(
    uint32_t address,
    uint32_t flags)
{
    uint32_t physical = pmm_alloc_page();

    if (!physical)
        return -1;

    if (vmm_map_page(
            address,
            physical,
            VMM_PAGE_USER |
            ((flags & ELF_PF_W) ? VMM_PAGE_WRITABLE : 0)) != 0)
    {
        pmm_free_page(physical);
        return -1;
    }

    volatile uint8_t *page =
        (volatile uint8_t *)(uintptr_t)address;

    for (uint32_t i = 0; i < PAGE_SIZE; i++)
        page[i] = 0;

    return 0;
}

int elf_loader_execute(const char *module_name)
{
    elf_module_t *module = find_module(module_name);

    if (!module)
    {
        terminal_writestring("ELF module not found.\n");
        return -1;
    }

    elf_header_t header;

    if (read_module(module, 0, &header, sizeof(header)) != 0)
        return -1;

    if (header.ident[0] != 0x7F ||
        header.ident[1] != 'E' ||
        header.ident[2] != 'L' ||
        header.ident[3] != 'F' ||
        header.ident[4] != 1 ||
        header.ident[5] != 1 ||
        header.type != ELF_ET_EXEC ||
        header.machine != ELF_EM_386 ||
        header.version != 1 ||
        header.ehsize != sizeof(elf_header_t) ||
        header.phentsize != sizeof(elf_program_header_t) ||
        !header.phnum ||
        header.phnum > ELF_PHDR_MAX)
    {
        terminal_writestring("Invalid or unsupported ELF file.\n");
        return -1;
    }

    uint32_t module_size = module->end - module->start;

    if (header.phoff > module_size ||
        (uint32_t)header.phnum >
        (module_size - header.phoff) / sizeof(elf_program_header_t))
    {
        terminal_writestring("Invalid ELF program-header table.\n");
        return -1;
    }

    elf_program_header_t headers[ELF_PHDR_MAX];
    uint32_t entry_executable = 0;

    for (uint32_t i = 0; i < header.phnum; i++)
    {
        uint32_t offset =
            header.phoff + i * sizeof(elf_program_header_t);

        if (read_module(
                module,
                offset,
                &headers[i],
                sizeof(elf_program_header_t)) != 0)
            return -1;

        elf_program_header_t *ph = &headers[i];

        if (ph->type != ELF_PT_LOAD)
            continue;

        if (ph->memsz < ph->filesz ||
            ph->offset > module_size ||
            ph->filesz > module_size - ph->offset ||
            (ph->align > 1 &&
             ((ph->align & (ph->align - 1U)) != 0 ||
              (ph->vaddr % ph->align) !=
              (ph->offset % ph->align))))
        {
            terminal_writestring("Invalid ELF load segment.\n");
            return -1;
        }

        /* Ignore valid empty PT_LOAD segments. */
        if (ph->memsz == 0)
        {
            if (ph->filesz != 0)
            {
                terminal_writestring("Invalid empty ELF segment.\n");
                return -1;
            }

            continue;
        }

        uint32_t stack_bottom =
            USER_STACK_TOP - USER_STACK_PAGES * PAGE_SIZE;

        if (ph->vaddr < USER_MIN ||
            ph->vaddr >= stack_bottom ||
            ph->memsz > stack_bottom - ph->vaddr)
        {
            terminal_writestring("Invalid ELF load segment.\n");
            return -1;
        }

        if ((ph->flags & ELF_PF_X) &&
            header.entry >= ph->vaddr &&
            header.entry < ph->vaddr + ph->memsz)
            entry_executable = 1;

        uint32_t first = ph->vaddr & ~(PAGE_SIZE - 1U);
        uint32_t last =
            (ph->vaddr + ph->memsz - 1U) & ~(PAGE_SIZE - 1U);

        for (uint32_t j = 0; j < i; j++)
        {
            if (headers[j].type != ELF_PT_LOAD ||
                headers[j].memsz == 0)
                continue;

            uint32_t other_first =
                headers[j].vaddr & ~(PAGE_SIZE - 1U);

            uint32_t other_last =
                (headers[j].vaddr + headers[j].memsz - 1U) &
                ~(PAGE_SIZE - 1U);

            if (first <= other_last && other_first <= last)
            {
                terminal_writestring("Overlapping ELF segments rejected.\n");
                return -1;
            }
        }
    }

    if (!entry_executable)
    {
        terminal_writestring("ELF entry is not executable.\n");
        return -1;
    }

    vmm_address_space_t *kernel_space =
        vmm_address_space_current();

    if (!kernel_space)
        return -1;

    vmm_address_space_t *space =
        (vmm_address_space_t *)kmalloc(sizeof(vmm_address_space_t));

    if (!space)
        return -1;

    space->directory = 0;
    space->physical_directory = 0;

    if (vmm_address_space_create(space) != 0)
    {
        kfree(space);
        return -1;
    }

    if (vmm_address_space_switch(space) != 0)
    {
        vmm_address_space_destroy(space);
        kfree(space);
        return -1;
    }

    int failed = 0;

    for (uint32_t i = 0; i < header.phnum && !failed; i++)
    {
        elf_program_header_t *ph = &headers[i];

        if (ph->type != ELF_PT_LOAD || ph->memsz == 0)
            continue;

        uint32_t first = ph->vaddr & ~(PAGE_SIZE - 1U);
        uint32_t last =
            (ph->vaddr + ph->memsz - 1U) & ~(PAGE_SIZE - 1U);

        for (uint32_t page = first; ; page += PAGE_SIZE)
        {
            if (map_user_page(page, ph->flags) != 0)
            {
                failed = 1;
                break;
            }

            if (page == last)
                break;
        }

        if (failed)
            break;

        if (ph->filesz &&
            read_module(
                module,
                ph->offset,
                (void *)(uintptr_t)ph->vaddr,
                ph->filesz) != 0)
            failed = 1;
    }

    uint32_t stack_bottom =
        USER_STACK_TOP - USER_STACK_PAGES * PAGE_SIZE;

    for (uint32_t page = stack_bottom;
         page < USER_STACK_TOP && !failed;
         page += PAGE_SIZE)
    {
        if (map_user_page(page, ELF_PF_W) != 0)
            failed = 1;
    }

    if (!failed)
    {
        int pid = process_create_user(
            module->name,
            header.entry,
            USER_STACK_TOP,
            space
        );

        if (pid < 0)
            failed = 1;
        else
        {
            if (vmm_address_space_switch(kernel_space) != 0)
                kernel_panic("Failed to restore kernel address space!");

            terminal_writestring("User process created. PID: ");
            print_number((uint32_t)pid);
            terminal_putchar('\n');
            return 0;
        }
    }

    if (vmm_address_space_switch(kernel_space) != 0)
        kernel_panic("Failed to restore kernel address space!");

    vmm_address_space_destroy(space);
    kfree(space);

    terminal_writestring("ELF loading failed.\n");
    return -1;
}
