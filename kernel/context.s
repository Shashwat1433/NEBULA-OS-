.section .text
.code32

.global context_switch

/*
 * void context_switch(uint32_t **old_stack,
 *                     uint32_t *new_stack);
 */

context_switch:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi

    movl 20(%esp), %eax
    movl %esp, (%eax)

    movl 24(%esp), %esp

    popl %edi
    popl %esi
    popl %ebx
    popl %ebp

    ret
