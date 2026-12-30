# NEBULA OS

Educational 32-bit x86 operating system built using C and GNU Assembly.

## Source Layout

| Folder | Responsibility |
|---|---|
| 01_Bootloader | GRUB Multiboot entry |
| 02_Kernel_Core | Kernel startup, GDT and panic |
| 03_Memory_Management | PMM, VMM and heap |
| 04_Interrupts | IDT, exceptions, PIC and IRQ |
| 05_Device_Drivers | Keyboard, timer and terminal |
| 06_Process_Management | Threads, scheduler and processes |
| 07_System_Calls | Ring 3 system calls |
| 08_Synchronization | Kernel mutex |
| 09_User_Mode_ELF | ELF loader and user init |
| 10_Shell | Interactive shell |
| 11_Filesystem | INITRD, RAMFS and VFS |
| include | Shared headers |
| tools/initrd | INITRD image generator |

## Requirements

- Ubuntu / WSL
- i686-elf cross compiler
- GRUB utilities
- xorriso
- QEMU
- Python 3

## Build and Run

    make clean
    make iso
    make run

## Filesystem

- INITRD: Read-only archive loaded by GRUB.
- RAMFS: Writable in-memory filesystem.
- VFS: Unified interface with RAMFS-over-INITRD lookup.

Shell commands:

    ls, dir
    touch
    cat
    write
    append
    rm, delete
    exists
    stat

Filesystem currently supports a flat namespace without directories.

## User Mode

GRUB loads kernel.elf, init.elf and initrd.img as Multiboot modules.

Use `modules` to list ELF modules and `exec init.elf` to request execution.

## Verification

Verified:
- Clean kernel and ISO build.
- QEMU boot with 128 MB RAM.
- Kernel subsystem initialization.
- Interactive shell.
- INITRD listing and reading.
- RAMFS create, write, append, read and delete.
- VFS overlay and INITRD read-only protection.
- Filesystem error handling.
- Final integration audit.

## Original Aviral Snapshot

The original GitHub main-branch files are preserved in `original-aviral-main/` for attribution and comparison.

## Project Status

Educational operating system under active development.
