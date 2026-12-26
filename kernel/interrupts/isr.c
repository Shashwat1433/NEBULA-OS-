
#include "../include/isr.h"
#include "../include/terminal.h"
#include "../include/panic.h"

void exception_handler(struct interrupt_frame *frame)
{
    terminal_writestring("\n\nNEBULA OS: CPU EXCEPTION\n");

    switch (frame->vector) {
        case 0:
            kernel_panic("Divide by zero");
        case 6:
            kernel_panic("Invalid opcode");
        case 8:
            kernel_panic("Double fault");
        case 13:
            kernel_panic("General protection fault");
        case 14:
            kernel_panic("Page fault");
        default:
            kernel_panic("Unhandled CPU exception");
    }
}
