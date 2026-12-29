
.set ALIGN,    1<<0
.set MEMINFO,  1<<1
.set FLAGS,    ALIGN | MEMINFO
.set MAGIC,    0x1BADB002
.set CHECKSUM, -(MAGIC + FLAGS)

.section .multiboot, "a"
.align 4
.long MAGIC
.long FLAGS
.long CHECKSUM

.section .text
.code32
.global _start
.type _start, @function

_start:
    cli

    # Save GRUB Multiboot information
    mov %eax, %esi
    mov %ebx, %ebp

    # Set up kernel stack
    mov $stack_top, %esp

    # Pass magic number and info address to kernel_main
    push %ebp
    push %esi
    call kernel_main

halt:
    cli
    hlt
    jmp halt

.section .bss
.align 16
stack_bottom:
.skip 16384
.global stack_top
stack_top:

