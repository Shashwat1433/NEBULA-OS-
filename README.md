# NEBULA OS

Educational 32-bit x86 operating system built using C and Assembly.

## Modules
- 01_Bootloader
- 02_Kernel_Core
- 03_Memory_Management (PMM, VMM, Heap)
- 04_Interrupts
- 05_Device_Drivers
- 06_Process_Management
- 07_System_Calls
- 08_Synchronization
- 09_User_Mode_ELF
- 10_Shell
- include
- docs

## Build
Requirements: i686-elf cross compiler, GRUB tools, xorriso.

    make clean
    make iso

Optional PMM self-test build:

    make clean
    make iso PMM_SELFTEST=1

Run:

    make run

Educational project under active development.
