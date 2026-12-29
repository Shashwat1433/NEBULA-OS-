.section .text
.code32

.extern syscall_dispatch
.extern usermode_return

.global syscall_entry
.type syscall_entry, @function

syscall_entry:
    cld
    pusha

    pushl %esp
    call syscall_dispatch
    addl $4, %esp

    cmpl $0x45584954, %eax
    je usermode_return
    movl %eax, 28(%esp)

    popa
    iret
