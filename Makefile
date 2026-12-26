AS = $(HOME)/opt/cross/bin/i686-elf-as
CC = $(HOME)/opt/cross/bin/i686-elf-gcc

CFLAGS = -std=gnu99 -ffreestanding -fno-pie -fno-stack-protector -O2 -Wall -Wextra
LDFLAGS = -T linker.ld -ffreestanding -fno-pie -nostdlib

.PHONY: all iso clean run

all: iso

boot.o: boot/boot.s
	$(AS) --32 $< -o $@

kernel.o: kernel/kernel.c
	$(CC) $(CFLAGS) -c $< -o $@

pmm.o: kernel/pmm.c kernel/include/pmm.h kernel/include/multiboot.h
	$(CC) $(CFLAGS) -c $< -o $@

vmm.o: kernel/memory/vmm.c kernel/include/vmm.h kernel/include/pmm.h
	$(CC) $(CFLAGS) -c $< -o $@

heap.o: kernel/memory/heap.c kernel/include/heap.h kernel/include/vmm.h kernel/include/pmm.h
	$(CC) $(CFLAGS) -c $< -o $@

shell.o: kernel/shell.c kernel/include/shell.h kernel/include/keyboard.h kernel/include/terminal.h
	$(CC) $(CFLAGS) -c $< -o $@

keyboard.o: kernel/drivers/keyboard.c kernel/include/keyboard.h kernel/include/terminal.h
	$(CC) $(CFLAGS) -c $< -o $@

terminal.o: kernel/drivers/terminal.c kernel/include/terminal.h
	$(CC) $(CFLAGS) -c $< -o $@

gdt.o: kernel/gdt.c kernel/include/gdt.h
	$(CC) $(CFLAGS) -c $< -o $@

gdt_asm.o: kernel/gdt.s
	$(AS) --32 $< -o $@

idt.o: kernel/interrupts/idt.c kernel/include/idt.h
	$(CC) $(CFLAGS) -c $< -o $@

isr.o: kernel/interrupts/isr.c kernel/include/isr.h kernel/include/terminal.h kernel/include/panic.h
	$(CC) $(CFLAGS) -c $< -o $@

isr_asm.o: kernel/interrupts/isr.s
	$(AS) --32 $< -o $@

panic.o: kernel/panic.c kernel/include/panic.h kernel/include/terminal.h
	$(CC) $(CFLAGS) -c $< -o $@

iso/boot/kernel.elf: boot.o kernel.o pmm.o vmm.o heap.o keyboard.o shell.o terminal.o gdt.o gdt_asm.o idt.o isr.o isr_asm.o panic.o linker.ld
	mkdir -p iso/boot
	$(CC) $(LDFLAGS) -o $@ boot.o kernel.o pmm.o vmm.o heap.o keyboard.o shell.o terminal.o gdt.o gdt_asm.o idt.o isr.o isr_asm.o panic.o -lgcc

iso: iso/boot/kernel.elf
	grub-file --is-x86-multiboot iso/boot/kernel.elf
	grub-mkrescue -o nebula.iso iso

run: iso
	qemu-system-i386 -accel tcg -cdrom nebula.iso

clean:
	rm -f boot.o kernel.o pmm.o vmm.o heap.o keyboard.o shell.o terminal.o gdt.o gdt_asm.o idt.o isr.o isr_asm.o panic.o
	rm -f iso/boot/kernel.elf nebula.iso
