
.section .rodata
.code32

.global user_program_start
.global user_program_end

user_program_start:
    movl $1, %eax
    movl $0x40002000, %ebx
    movl $25, %ecx
    int $0x80

    movl $2, %eax
    int $0x80

1:
    jmp 1b

user_program_end:
