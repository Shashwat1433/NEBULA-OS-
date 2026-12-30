AS = $(HOME)/opt/cross/bin/i686-elf-as
CC = $(HOME)/opt/cross/bin/i686-elf-gcc

CFLAGS = -std=gnu99 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -O2 -Wall -Wextra -Iinclude/Kernel_Core -Iinclude/Memory_Management/PMM -Iinclude/Memory_Management/VMM -Iinclude/Memory_Management/Heap -Iinclude/Interrupts -Iinclude/Device_Drivers/Keyboard -Iinclude/Device_Drivers/Terminal -Iinclude/Device_Drivers/Timer -Iinclude/Process_Management -Iinclude/System_Calls -Iinclude/Synchronization -Iinclude/User_Mode_ELF -Iinclude/Shell -Iinclude/Filesystem -Iinclude/Filesystem/INITRD -Iinclude/Filesystem/RAMFS -Iinclude/Filesystem/VFS
LDFLAGS = -T linker.ld -ffreestanding -fno-pie -nostdlib

USER_CFLAGS = -m32 -std=gnu99 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -O2 -Wall -Wextra

HEADERS = $(shell find include -type f -name '*.h')
GRUB_CFG = grub/grub.cfg

KERNEL_OBJECTS = boot.o kernel.o pmm.o vmm.o heap.o keyboard.o timer.o shell.o terminal.o gdt.o gdt_asm.o idt.o isr.o isr_asm.o irq.o irq_asm.o panic.o scheduler.o process.o context.o syscall.o syscall_asm.o elf_loader.o mutex.o initrd.o ramfs.o vfs.o

ifeq ($(PMM_SELFTEST),1)
CFLAGS += -DPMM_SELFTEST
KERNEL_OBJECTS += pmm_test.o
endif

.PHONY: all iso clean run initrd-force

all: iso

boot.o: 01_Bootloader/Entry/boot.s
	$(AS) --32 $< -o $@

kernel.o: 02_Kernel_Core/Startup/kernel.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

pmm.o: 03_Memory_Management/PMM/pmm.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

pmm_test.o: 03_Memory_Management/PMM/pmm_test.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

vmm.o: 03_Memory_Management/VMM/vmm.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

heap.o: 03_Memory_Management/Heap/heap.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

shell.o: 10_Shell/Core/shell.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

keyboard.o: 05_Device_Drivers/Keyboard/keyboard.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

timer.o: 05_Device_Drivers/Timer/timer.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

terminal.o: 05_Device_Drivers/Terminal/terminal.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

gdt.o: 02_Kernel_Core/GDT/gdt.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

gdt_asm.o: 02_Kernel_Core/GDT/gdt.s
	$(AS) --32 $< -o $@

idt.o: 04_Interrupts/IDT/idt.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

isr.o: 04_Interrupts/Exceptions/isr.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

isr_asm.o: 04_Interrupts/Exceptions/isr.s
	$(AS) --32 $< -o $@

irq.o: 04_Interrupts/IRQ/irq.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

irq_asm.o: 04_Interrupts/IRQ/irq.s
	$(AS) --32 $< -o $@

panic.o: 02_Kernel_Core/Panic/panic.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

process.o: 06_Process_Management/Process/process.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

scheduler.o: 06_Process_Management/Scheduler/scheduler.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

context.o: 06_Process_Management/Context_Switch/context.s
	$(AS) --32 $< -o $@

mutex.o: 08_Synchronization/Mutex/mutex.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

syscall.o: 07_System_Calls/Interface/syscall.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

syscall_asm.o: 07_System_Calls/Interface/syscall.s
	$(AS) --32 $< -o $@

elf_loader.o: 09_User_Mode_ELF/Loader/elf_loader.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@


initrd.o: 11_Filesystem/INITRD/initrd.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

ramfs.o: 11_Filesystem/RAMFS/ramfs.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

vfs.o: 11_Filesystem/VFS/vfs.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

user_init.o: 09_User_Mode_ELF/Init/init.c
	$(CC) $(USER_CFLAGS) -c $< -o $@

iso/boot/kernel.elf: $(KERNEL_OBJECTS) linker.ld
	mkdir -p iso/boot
	$(CC) $(LDFLAGS) -o $@ $(KERNEL_OBJECTS) -lgcc

iso/boot/init.elf: user_init.o 09_User_Mode_ELF/Init/linker.ld
	mkdir -p iso/boot
	$(CC) -m32 -nostdlib -no-pie -Wl,-T,09_User_Mode_ELF/Init/linker.ld -Wl,--build-id=none -o $@ user_init.o

initrd-force:

iso/boot/initrd.img: initrd-force tools/initrd/mkinitrd.py $(wildcard tools/initrd/root/*)
	mkdir -p iso/boot
	python3 tools/initrd/mkinitrd.py $@ tools/initrd/root

iso/boot/grub/grub.cfg: $(GRUB_CFG)
	mkdir -p iso/boot/grub
	cp $(GRUB_CFG) $@

iso: iso/boot/kernel.elf iso/boot/init.elf iso/boot/initrd.img iso/boot/grub/grub.cfg
	grub-file --is-x86-multiboot iso/boot/kernel.elf
	grub-mkrescue -o nebula.iso iso

run: iso
	qemu-system-i386 -accel tcg -m 128M -cdrom nebula.iso

clean:
	rm -f $(KERNEL_OBJECTS) pmm_test.o user_init.o usermode.o user_program.o
	rm -f iso/boot/kernel.elf iso/boot/init.elf iso/boot/initrd.img iso/boot/grub/grub.cfg nebula.iso
