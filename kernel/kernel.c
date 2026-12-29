#include <stdint.h>

#include "include/vmm.h"
#include "include/heap.h"
#include "include/keyboard.h"
#include "include/shell.h"
#include "include/gdt.h"
#include "include/idt.h"
#include "include/irq.h"
#include "include/timer.h"
#include "include/terminal.h"
#include "include/panic.h"
#include "include/scheduler.h"
#include "include/process.h"
#include "include/mutex.h"
#include "include/multiboot.h"
#include "include/pmm.h"
#include "include/syscall.h"

extern void enter_user_mode(uint32_t entry, uint32_t user_stack);
extern uint8_t user_program_start[];
extern uint8_t user_program_end[];
extern uint8_t stack_top;

static mutex_t test_mutex;
static volatile uint32_t shared_counter = 0;

extern uint8_t __kernel_start;
extern uint8_t __kernel_end;

static void print_hex(uint32_t value)
{
    const char hex[] = "0123456789ABCDEF";
    char out[9];

    for (int i = 7; i >= 0; i--)
    {
        out[i] = hex[value & 0xF];
        value >>= 4;
    }

    out[8] = '\0';
    terminal_writestring("0x");
    terminal_writestring(out);
}

static void print_counter(uint32_t value)
{
    char buffer[11];
    int i = 0;

    if (value == 0)
    {
        terminal_writestring("0");
        return;
    }

    while (value > 0)
    {
        buffer[i++] = '0' + (value % 10);
        value /= 10;
    }

    while (i > 0)
        terminal_putchar(buffer[--i]);
}

static void read_memory_map(multiboot_info_t *info)
{
    if (!(info->flags & MULTIBOOT_INFO_MEM_MAP))
        kernel_panic("No memory map!");

    terminal_writestring("\n--- MEMORY MAP ---\n");

    uint32_t offset = 0;

    while (offset < info->mmap_length)
    {
        multiboot_mmap_entry_t *entry =
            (multiboot_mmap_entry_t *)
            (uintptr_t)(info->mmap_addr + offset);

        if (entry->size < 20 ||
            entry->size + sizeof(entry->size) >
            info->mmap_length - offset)
            kernel_panic("Invalid memory map!");

        terminal_writestring("Base: ");
        print_hex((uint32_t)entry->addr);
        terminal_writestring(" Length: ");
        print_hex((uint32_t)entry->len);
        terminal_writestring("\n");

        offset += entry->size + sizeof(entry->size);
    }
}


static void worker_a(void *argument)
{
    (void)argument;

    for (int i = 0; i < 3; i++)
    {
        mutex_lock(&test_mutex);
        shared_counter++;
        scheduler_yield();
        terminal_writestring("Thread A counter: ");
        print_counter(shared_counter);
        terminal_writestring("\\n");
        mutex_unlock(&test_mutex);
        scheduler_yield();
    }
}

static void worker_b(void *argument)
{
    (void)argument;

    for (int i = 0; i < 3; i++)
    {
        mutex_lock(&test_mutex);
        shared_counter++;
        scheduler_yield();
        terminal_writestring("Thread B counter: ");
        print_counter(shared_counter);
        terminal_writestring("\\n");
        mutex_unlock(&test_mutex);
        scheduler_yield();
    }
}

void kernel_main(uint32_t magic, uint32_t multiboot_info_address)
{
    terminal_initialize();
    terminal_writestring("NEBULA OS\nKernel started.\n");

    if (magic != MULTIBOOT_BOOTLOADER_MAGIC)
        kernel_panic("Invalid Multiboot magic!");

    if (multiboot_info_address == 0)
        kernel_panic("Multiboot info is NULL!");

    gdt_initialize();
    idt_init();
    irq_init();
    terminal_writestring("IRQ system initialized.\n");

    terminal_writestring("GDT initialized.\n");
    terminal_writestring("IDT initialized.\n");

    multiboot_info_t *info =
        (multiboot_info_t *)(uintptr_t)multiboot_info_address;

    read_memory_map(info);

    terminal_writestring("\nInitializing advanced PMM...\n");

    pmm_status_t status = pmm_init(
        magic,
        info,
        (phys_addr_t)(uintptr_t)&__kernel_start,
        (phys_addr_t)(uintptr_t)&__kernel_end
    );

    if (status != PMM_OK)
    {
        terminal_writestring("PMM ERROR: ");
        terminal_writestring(pmm_strerror(status));
        terminal_writestring("\n");
        kernel_panic("PMM initialization failed!");
    }

    terminal_writestring("PMM initialized successfully.\n");

    terminal_writestring("Total pages: ");
    print_hex(pmm_get_total_pages());
    terminal_writestring("\nFree pages: ");
    print_hex(pmm_get_free_pages());
    terminal_writestring("\nReserved pages: ");
    print_hex(pmm_get_reserved_pages());
    terminal_writestring("\n");

    uint32_t page = pmm_alloc_page();

    if (page == 0)
        kernel_panic("PMM allocation failed!");

    terminal_writestring("Allocated page: ");
    print_hex(page);
    terminal_writestring("\n");

    if (pmm_free_page(page) != PMM_OK)
        kernel_panic("PMM free test failed!");

    terminal_writestring("PMM test passed.\n");

    terminal_writestring("Initializing paging...\n");

    if (vmm_initialize() != 0)
        kernel_panic("VMM initialization failed!");

    terminal_writestring("Paging enabled.\n");

    uint32_t mapping_page = pmm_alloc_page();

    if (mapping_page == 0)
        kernel_panic("Mapping allocation failed!");

    if (vmm_map_page(0x00400000, mapping_page,
                     VMM_PAGE_WRITABLE) != 0)
    {
        pmm_free_page(mapping_page);
        kernel_panic("Mapping failed!");
    }

    volatile uint32_t *test =
        (volatile uint32_t *)0x00400000;

    *test = 0x12345678;

    if (*test != 0x12345678)
        kernel_panic("VMM read/write failed!");

    terminal_writestring("VMM test passed.\n");

    vmm_unmap_page(0x00400000);

    if (pmm_free_page(mapping_page) != PMM_OK)
        kernel_panic("Mapping page free failed!");

    vmm_address_space_t *kernel_space = vmm_address_space_current();
    vmm_address_space_t test_space = {0, 0};

    if (!kernel_space)
        kernel_panic("Kernel address space missing!");

    if (vmm_address_space_create(&test_space) != 0)
        kernel_panic("Address-space creation failed!");

    if (vmm_address_space_switch(&test_space) != 0)
        kernel_panic("Address-space switch failed!");

    uint32_t user_page = pmm_alloc_page();
    if (!user_page)
        kernel_panic("User page allocation failed!");

    if (vmm_map_page(0x40000000, user_page,
                     VMM_PAGE_WRITABLE | VMM_PAGE_USER) != 0)
        kernel_panic("User page mapping failed!");

    uint32_t *user_test = (uint32_t *)0x40000000;
    *user_test = 0xB16B00B5;

    if (*user_test != 0xB16B00B5)
        kernel_panic("User mapping read/write failed!");

    uint32_t *user_table =
        (uint32_t *)(uintptr_t)(test_space.directory[256] & 0xFFFFF000);

    if (!(test_space.directory[256] & 0x004) ||
        !(user_table[0] & 0x004))
        kernel_panic("User permission flags missing!");

    if (!vmm_user_range_valid(0x40000000, 4))
        kernel_panic("Valid user range rejected!");

    if (!vmm_user_range_valid(0x40000000, PAGE_SIZE))
        kernel_panic("Valid user page rejected!");

    if (vmm_user_range_valid(0x00100000, 4))
        kernel_panic("Kernel memory accepted as user memory!");

    if (vmm_user_range_valid(0x40001000, 4))
        kernel_panic("Unmapped memory accepted as user memory!");

    if (vmm_user_range_valid(0x40000000, PAGE_SIZE + 1))
        kernel_panic("Cross-page invalid range accepted!");

    terminal_writestring("User memory validation test passed.\\n");

    const char syscall_message[] = "SYS_WRITE dispatch test passed.\\n";
    char *user_buffer = (char *)0x40000000;

    for (uint32_t i = 0; i < sizeof(syscall_message); i++)
        user_buffer[i] = syscall_message[i];

    uint32_t syscall_result;

    __asm__ volatile (
        "int $0x80"
        : "=a"(syscall_result)
        : "0"(SYS_WRITE),
          "b"(0x40000000U),
          "c"((uint32_t)(sizeof(syscall_message) - 1))
        : "memory", "cc"
    );

    if (syscall_result != sizeof(syscall_message) - 1)
        kernel_panic("SYS_WRITE int 0x80 failed!");

    terminal_writestring("INT 0x80 syscall test passed.\\n");


    vmm_unmap_page(0x40000000);

    if (vmm_address_space_switch(kernel_space) != 0)
        kernel_panic("Kernel address-space restore failed!");

    if (pmm_free_page(user_page) != PMM_OK)
        kernel_panic("User page free failed!");

    vmm_address_space_destroy(&test_space);
    terminal_writestring("User mapping test passed.\\n");

    terminal_writestring("Address-space test passed.\\n");

    terminal_writestring("Initializing heap...\n");

    if (heap_initialize() != 0)
        kernel_panic("Heap initialization failed!");

    terminal_writestring("Heap initialized.\n");

    uint32_t *a = (uint32_t *)kmalloc(128);
    uint32_t *b = (uint32_t *)kmalloc(256);

    if (a == 0 || b == 0)
        kernel_panic("Heap allocation failed!");

    a[0] = 0xCAFEBABE;
    b[0] = 0x1234ABCD;

    if (a[0] != 0xCAFEBABE || b[0] != 0x1234ABCD)
        kernel_panic("Heap read/write failed!");

    terminal_writestring("Heap allocation test passed.\n");

    kfree(a);
    kfree(b);

    terminal_writestring("Heap memory freed.\n");

    terminal_writestring("NEBULA OS: HEAP TEST PASSED!\n");

    terminal_writestring("\nStarting Ring 3 test...\n");

    vmm_address_space_t ring3_space = {0, 0};

    if (vmm_address_space_create(&ring3_space) != 0)
        kernel_panic("Ring 3 address space creation failed!");

    if (vmm_address_space_switch(&ring3_space) != 0)
        kernel_panic("Ring 3 address space switch failed!");

    uint32_t ring3_code_page = pmm_alloc_page();
    uint32_t ring3_stack_page = pmm_alloc_page();
    uint32_t ring3_data_page = pmm_alloc_page();
    void *ring3_kernel_stack = kmalloc(4096);

    if (!ring3_code_page || !ring3_stack_page ||
        !ring3_data_page || !ring3_kernel_stack)
        kernel_panic("Ring 3 memory allocation failed!");

    if (vmm_map_page(0x40000000, ring3_code_page,
                     VMM_PAGE_USER | VMM_PAGE_WRITABLE) != 0)
        kernel_panic("Ring 3 code mapping failed!");

    if (vmm_map_page(0x40001000, ring3_stack_page,
                     VMM_PAGE_USER | VMM_PAGE_WRITABLE) != 0)
        kernel_panic("Ring 3 stack mapping failed!");

    if (vmm_map_page(0x40002000, ring3_data_page,
                     VMM_PAGE_USER | VMM_PAGE_WRITABLE) != 0)
        kernel_panic("Ring 3 data mapping failed!");

    uint32_t code_size =
        (uint32_t)(user_program_end - user_program_start);

    if (code_size == 0 || code_size > PAGE_SIZE)
        kernel_panic("Invalid Ring 3 program size!");

    uint8_t *ring3_code = (uint8_t *)0x40000000;
    for (uint32_t i = 0; i < code_size; i++)
        ring3_code[i] = user_program_start[i];

    const char ring3_message[] = "Ring 3 SYS_WRITE passed!\n";
    char *ring3_data = (char *)0x40002000;

    for (uint32_t i = 0; i < sizeof(ring3_message) - 1; i++)
        ring3_data[i] = ring3_message[i];

    gdt_set_kernel_stack(
        (uint32_t)(uintptr_t)ring3_kernel_stack + 4096U
    );

    enter_user_mode(0x40000000, 0x40002000);

    gdt_set_kernel_stack((uint32_t)(uintptr_t)&stack_top);

    terminal_writestring("Ring 3 execution and SYS_EXIT passed.\n");

    vmm_unmap_page(0x40000000);
    vmm_unmap_page(0x40001000);
    vmm_unmap_page(0x40002000);

    if (vmm_address_space_switch(vmm_address_space_current()) != 0)
        kernel_panic("Ring 3 address space restore failed!");

    if (vmm_address_space_switch(kernel_space) != 0)
        kernel_panic("Kernel address space restore failed!");

    if (pmm_free_page(ring3_code_page) != PMM_OK ||
        pmm_free_page(ring3_stack_page) != PMM_OK ||
        pmm_free_page(ring3_data_page) != PMM_OK)
        kernel_panic("Ring 3 page cleanup failed!");

    kfree(ring3_kernel_stack);
    vmm_address_space_destroy(&ring3_space);



    terminal_writestring("\nInitializing scheduler...\n");

    mutex_initialize(&test_mutex);
    scheduler_initialize();
    process_initialize();

    if (process_create("worker-A", worker_a, 0) < 0)
        kernel_panic("Thread A creation failed!");

    if (process_create("worker-B", worker_b, 0) < 0)
        kernel_panic("Thread B creation failed!");


    terminal_writestring("Kernel threads created.\n");
    terminal_writestring("Initializing PIT timer...\\n");
    timer_initialize(100);
    terminal_writestring("PIT timer initialized at 100 Hz.\\n");

    scheduler_start();
    terminal_writestring("Preemptive scheduler started.\\n");

    keyboard_initialize();
    shell_run();
}
