#include <stdint.h>

#include "multiboot.h"
#include "pmm.h"
#include "vmm.h"
#include "heap.h"
#include "gdt.h"
#include "idt.h"
#include "irq.h"
#include "timer.h"
#include "terminal.h"
#include "keyboard.h"
#include "shell.h"
#include "scheduler.h"
#include "process.h"
#include "syscall.h"
#include "elf_loader.h"
#include "initrd.h"
#include "vfs.h"
#include "panic.h"
#ifdef PMM_SELFTEST
#include "pmm_test.h"
#endif

extern uint8_t __kernel_start;
extern uint8_t __kernel_end;

void kernel_main(uint32_t magic, uint32_t multiboot_info_address)
{
    terminal_initialize();

    terminal_writestring("NEBULA OS\n");
    terminal_writestring("Starting kernel...\n");

    if (magic != MULTIBOOT_BOOTLOADER_MAGIC)
        kernel_panic("Invalid Multiboot magic!");

    if (!multiboot_info_address)
        kernel_panic("Multiboot information missing!");

    /*
     * Capture module metadata while physical memory
     * is still directly accessible.
     */
    initrd_capture(magic, multiboot_info_address);
    elf_loader_capture(magic, multiboot_info_address);

    terminal_writestring("Boot modules captured.\n");

    gdt_initialize();
    terminal_writestring("GDT initialized.\n");

    idt_init();
    terminal_writestring("IDT initialized.\n");

    irq_init();
    terminal_writestring("Interrupt system initialized.\n");

    multiboot_info_t *info =
        (multiboot_info_t *)(uintptr_t)multiboot_info_address;

    if (pmm_init(
            magic,
            info,
            (phys_addr_t)(uintptr_t)&__kernel_start,
            (phys_addr_t)(uintptr_t)&__kernel_end) != PMM_OK)
    {
        kernel_panic("Physical memory initialization failed!");
    }

    terminal_writestring("Physical memory manager initialized.\n");

#ifdef PMM_SELFTEST
    terminal_writestring("Running PMM self-tests...\n");
    if (pmm_selftest(
            magic, info,
            (phys_addr_t)(uintptr_t)&__kernel_start,
            (phys_addr_t)(uintptr_t)&__kernel_end) != 0)
        kernel_panic("PMM self-test failed!");
#endif


    if (vmm_initialize() != 0)
        kernel_panic("Virtual memory initialization failed!");

    terminal_writestring("Virtual memory manager initialized.\n");

    if (heap_initialize() != 0)
        kernel_panic("Kernel heap initialization failed!");

    terminal_writestring("Kernel heap initialized.\n");

    if (vfs_initialize() != 0)
        kernel_panic("Filesystem initialization failed!");

    terminal_writestring("Filesystem initialized.\n");

    syscall_initialize();
    terminal_writestring("System call interface initialized.\n");

    scheduler_initialize();
    process_initialize();

    terminal_writestring("Process manager initialized.\n");

    timer_initialize(100);
    terminal_writestring("System timer initialized.\n");

    keyboard_initialize();
    terminal_writestring("Keyboard initialized.\n");

    terminal_writestring("\nNEBULA OS startup complete.\n");

    scheduler_start();

    shell_run();

    kernel_panic("Shell unexpectedly returned!");
}
