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
.extern kernel_main

_start:
    cli
    cld

    mov %eax, %esi
    mov %ebx, %ebp

    mov $stack_top, %esp
    and $-16, %esp
    sub $8, %esp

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

.section .note.GNU-stack,"",@progbits
