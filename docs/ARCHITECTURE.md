# NEBULA OS Architecture

1. GRUB loads the Multiboot kernel.
2. Assembly entry establishes the kernel stack.
3. Kernel initializes GDT and interrupt handling.
4. Memory managers and device drivers are initialized.
5. Process, system-call and user-mode facilities are initialized.
6. The interactive shell starts.
