AS = $(HOME)/opt/cross/bin/i686-elf-as
CC = $(HOME)/opt/cross/bin/i686-elf-gcc

CFLAGS = -std=gnu99 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -O2 -Wall -Wextra -Iinclude
LDFLAGS = -T linker.ld -ffreestanding -fno-pie -nostdlib

USER_CFLAGS = -m32 -std=gnu99 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -O2 -Wall -Wextra

HEADERS = $(wildcard include/*.h)
GRUB_CFG = grub/grub.cfg

KERNEL_OBJECTS = boot.o kernel.o pmm.o vmm.o heap.o keyboard.o timer.o shell.o terminal.o gdt.o gdt_asm.o idt.o isr.o isr_asm.o irq.o irq_asm.o panic.o scheduler.o process.o context.o syscall.o syscall_asm.o elf_loader.o mutex.o initrd.o ramfs.o vfs.o

ifeq ($(PMM_SELFTEST),1)
CFLAGS += -DPMM_SELFTEST
KERNEL_OBJECTS += pmm_test.o
endif

.PHONY: all iso clean run initrd-force

all: iso

boot.o: 01_Bootloader/boot.s
	$(AS) --32 $< -o $@

kernel.o: 02_Kernel_Core/kernel.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

pmm.o: 03_Memory_Management/PMM/pmm.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

pmm_test.o: 03_Memory_Management/PMM/pmm_test.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

vmm.o: 03_Memory_Management/VMM/vmm.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

heap.o: 03_Memory_Management/Heap/heap.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

shell.o: 10_Shell/shell.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

keyboard.o: 05_Device_Drivers/Keyboard/keyboard.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

timer.o: 05_Device_Drivers/Timer/timer.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

terminal.o: 05_Device_Drivers/Terminal/terminal.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

gdt.o: 02_Kernel_Core/gdt.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

gdt_asm.o: 02_Kernel_Core/gdt.s
	$(AS) --32 $< -o $@

idt.o: 04_Interrupts/idt.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

isr.o: 04_Interrupts/isr.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

isr_asm.o: 04_Interrupts/isr.s
	$(AS) --32 $< -o $@

irq.o: 04_Interrupts/irq.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

irq_asm.o: 04_Interrupts/irq.s
	$(AS) --32 $< -o $@

panic.o: 02_Kernel_Core/panic.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

process.o: 06_Process_Management/process.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

scheduler.o: 06_Process_Management/scheduler.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

context.o: 06_Process_Management/context.s
	$(AS) --32 $< -o $@

mutex.o: 08_Synchronization/mutex.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

syscall.o: 07_System_Calls/syscall.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

syscall_asm.o: 07_System_Calls/syscall.s
	$(AS) --32 $< -o $@

elf_loader.o: 09_User_Mode_ELF/elf_loader.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@


initrd.o: 11_Filesystem/initrd.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

ramfs.o: 11_Filesystem/ramfs.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

vfs.o: 11_Filesystem/vfs.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

user_init.o: 09_User_Mode_ELF/init.c
	$(CC) $(USER_CFLAGS) -c $< -o $@

iso/boot/kernel.elf: $(KERNEL_OBJECTS) linker.ld
	mkdir -p iso/boot
	$(CC) $(LDFLAGS) -o $@ $(KERNEL_OBJECTS) -lgcc

iso/boot/init.elf: user_init.o 09_User_Mode_ELF/linker.ld
	mkdir -p iso/boot
	$(CC) -m32 -nostdlib -no-pie -Wl,-T,09_User_Mode_ELF/linker.ld -Wl,--build-id=none -o $@ user_init.o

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
