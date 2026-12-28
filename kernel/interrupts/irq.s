.section .text
.code32

.extern irq_handler
.extern scheduler_irq_tick

.macro IRQ n
.global irq\n
irq\n:
    pushl $0
    pushl $\n
    jmp irq_common
.endm

IRQ 0
IRQ 1
IRQ 2
IRQ 3
IRQ 4
IRQ 5
IRQ 6
IRQ 7
IRQ 8
IRQ 9
IRQ 10
IRQ 11
IRQ 12
IRQ 13
IRQ 14
IRQ 15

irq_common:
    pusha
    cld

    pushl 32(%esp)
    call irq_handler
    addl $4, %esp

    /* Only PIT IRQ0 triggers automatic scheduling. */
    cmpl $0, 32(%esp)
    jne irq_restore

    pushl %esp
    call scheduler_irq_tick
    addl $4, %esp

    movl %eax, %esp

irq_restore:
    popa
    addl $8, %esp
    iret
