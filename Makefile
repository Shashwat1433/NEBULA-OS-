AS = $(HOME)/opt/cross/bin/i686-elf-as
CC = $(HOME)/opt/cross/bin/i686-elf-gcc

CFLAGS = -std=gnu99 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -O2 -Wall -Wextra
LDFLAGS = -T linker.ld -ffreestanding -fno-pie -nostdlib

USER_CFLAGS = -m32 -std=gnu99 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -O2 -Wall -Wextra

HEADERS = $(wildcard kernel/include/*.h)

KERNEL_OBJECTS = boot.o kernel.o pmm.o vmm.o heap.o keyboard.o timer.o shell.o terminal.o gdt.o gdt_asm.o idt.o isr.o isr_asm.o irq.o irq_asm.o panic.o scheduler.o process.o context.o syscall.o syscall_asm.o elf_loader.o mutex.o

ifeq ($(PMM_SELFTEST),1)
CFLAGS += -DPMM_SELFTEST
KERNEL_OBJECTS += pmm_test.o
endif


.PHONY: all iso clean run

all: iso

boot.o: boot/boot.s
	$(AS) --32 $< -o $@

kernel.o: kernel/kernel.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

pmm.o: kernel/pmm.c kernel/include/pmm.h kernel/include/multiboot.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

vmm.o: kernel/memory/vmm.c kernel/include/vmm.h kernel/include/pmm.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

heap.o: kernel/memory/heap.c kernel/include/heap.h kernel/include/vmm.h kernel/include/pmm.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

shell.o: kernel/shell.c kernel/include/shell.h kernel/include/elf_loader.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

keyboard.o: kernel/drivers/keyboard.c kernel/include/keyboard.h kernel/include/terminal.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

terminal.o: kernel/drivers/terminal.c kernel/include/terminal.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

gdt.o: kernel/gdt.c kernel/include/gdt.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

gdt_asm.o: kernel/gdt.s
	$(AS) --32 $< -o $@

idt.o: kernel/interrupts/idt.c kernel/include/idt.h kernel/include/isr.h kernel/include/irq.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

isr.o: kernel/interrupts/isr.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

isr_asm.o: kernel/interrupts/isr.s
	$(AS) --32 $< -o $@

irq.o: kernel/interrupts/irq.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

irq_asm.o: kernel/interrupts/irq.s
	$(AS) --32 $< -o $@

timer.o: kernel/timer.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

panic.o: kernel/panic.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

process.o: kernel/process.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

scheduler.o: kernel/scheduler.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

mutex.o: kernel/mutex.c kernel/include/mutex.h kernel/include/scheduler.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

context.o: kernel/context.s
	$(AS) --32 $< -o $@

syscall.o: kernel/syscall.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

syscall_asm.o: kernel/interrupts/syscall.s
	$(AS) --32 $< -o $@

elf_loader.o: kernel/elf_loader.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

user_init.o: user/init.c
	$(CC) $(USER_CFLAGS) -c $< -o $@

pmm_test.o: kernel/pmm_test.c kernel/include/pmm_test.h $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

iso/boot/kernel.elf: $(KERNEL_OBJECTS) linker.ld
	mkdir -p iso/boot
	$(CC) $(LDFLAGS) -o $@ $(KERNEL_OBJECTS) -lgcc

iso/boot/init.elf: user_init.o user/linker.ld
	mkdir -p iso/boot
	$(CC) -m32 -nostdlib -no-pie -Wl,-T,user/linker.ld -Wl,--build-id=none -o $@ user_init.o

iso: iso/boot/kernel.elf iso/boot/init.elf
	grub-file --is-x86-multiboot iso/boot/kernel.elf
	grub-mkrescue -o nebula.iso iso

run: iso
	qemu-system-i386 -accel tcg -cdrom nebula.iso

clean:
	rm -f $(KERNEL_OBJECTS) pmm_test.o user_init.o usermode.o user_program.o
	rm -f iso/boot/kernel.elf iso/boot/init.elf nebula.iso
