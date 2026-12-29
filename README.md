# NEBULA OS

Educational 32-bit x86 operating system built with C and GNU Assembly.

## Active source layout

| Folder | Responsibility |
|---|---|
| `01_Bootloader` | GRUB Multiboot entry and kernel stack |
| `02_Kernel_Core` | Kernel startup, GDT and panic handling |
| `03_Memory_Management` | PMM, VMM and kernel heap |
| `04_Interrupts` | IDT, CPU exceptions, PIC and IRQ stubs |
| `05_Device_Drivers` | Keyboard, timer and terminal |
| `06_Process_Management` | Threads, scheduler and processes |
| `07_System_Calls` | Ring 3 syscall entry and dispatch |
| `08_Synchronization` | Kernel mutex |
| `09_User_Mode_ELF` | ELF loader and user init program |
| `10_Shell` | Interactive kernel shell |
| `include` | Shared kernel headers |
| `docs` | Architecture notes |
| `grub/grub.cfg` | Reproducible GRUB boot menu |

## Build requirements

Ubuntu/WSL with the `i686-elf` cross compiler, GRUB utilities, xorriso and QEMU.

```sh
make clean
make iso
make run
```

Optional PMM self-test build:

```sh
make clean
make iso PMM_SELFTEST=1
```

The ISO boot configuration loads `/boot/kernel.elf` and passes `/boot/init.elf` as the Multiboot module named `init.elf`. At the NEBULA shell, use `modules` to list captured modules and `exec init.elf` to request execution.

## Original Aviral main-branch snapshot

The files from the original GitHub `main` branch are preserved under `original-aviral-main/`. This is an archival snapshot for attribution and comparison; the active build uses the organized folders above. The original branch's PMM and exception test logs are retained there as evidence, not treated as proof that the expanded kernel has passed the same runtime tests.

## Verification status

The organized kernel and ISO were successfully built locally with `make clean && make iso PMM_SELFTEST=1`. The PMM test code was compiled into that ISO; a QEMU runtime run of this expanded, reorganized build is still pending. The linker currently reports an RWX LOAD-segment warning that should be addressed in a later linker-hardening pass.

This is an educational OS project under active development.
