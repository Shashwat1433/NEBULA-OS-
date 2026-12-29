
.section .text
.code32

.global enter_user_mode
.global usermode_return
.extern usermode_kernel_esp

enter_user_mode:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    movl %esp, usermode_kernel_esp

    movl 20(%esp), %eax
    movl 24(%esp), %edx

    pushl $0x23
    pushl %edx
    pushfl
    popl %ecx
    orl $0x200, %ecx
    pushl %ecx
    pushl $0x1B
    pushl %eax
    iret

usermode_return:
    movl usermode_kernel_esp, %esp
    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    ret

.section .bss
.align 4
usermode_kernel_esp:
    .long 0
