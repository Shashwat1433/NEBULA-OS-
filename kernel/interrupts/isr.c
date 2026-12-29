#include <stdint.h>

#include "../include/isr.h"
#include "../include/terminal.h"
#include "../include/panic.h"

static void print_hex(uint32_t value)
{
    static const char digits[] = "0123456789ABCDEF";

    terminal_writestring("0x");

    for (int shift = 28; shift >= 0; shift -= 4)
        terminal_putchar(digits[(value >> shift) & 0xF]);
}

void exception_handler(struct interrupt_frame *frame)
{
    const char *name = "Unknown exception";

    switch (frame->vector) {
        case 0:  name = "Divide by zero"; break;
        case 1:  name = "Debug"; break;
        case 2:  name = "Non-maskable interrupt"; break;
        case 3:  name = "Breakpoint"; break;
        case 4:  name = "Overflow"; break;
        case 5:  name = "Bound range exceeded"; break;
        case 6:  name = "Invalid opcode"; break;
        case 7:  name = "Device not available"; break;
        case 8:  name = "Double fault"; break;
        case 9:  name = "Coprocessor segment overrun"; break;
        case 10: name = "Invalid TSS"; break;
        case 11: name = "Segment not present"; break;
        case 12: name = "Stack-segment fault"; break;
        case 13: name = "General protection fault"; break;
        case 14: name = "Page fault"; break;
        case 16: name = "x87 floating-point exception"; break;
        case 17: name = "Alignment check"; break;
        case 18: name = "Machine check"; break;
        case 19: name = "SIMD floating-point exception"; break;
        case 20: name = "Virtualization exception"; break;
        case 21: name = "Control protection exception"; break;
        case 29: name = "VMM communication exception"; break;
        case 30: name = "Security exception"; break;
    }

    terminal_writestring("\n\nNEBULA OS: CPU EXCEPTION\n");

    terminal_writestring("Name: ");
    terminal_writestring(name);

    terminal_writestring("\nVector: ");
    print_hex(frame->vector);

    terminal_writestring("\nError code: ");
    print_hex(frame->error_code);

    terminal_writestring("\nInstruction EIP: ");
    print_hex(frame->eip);

    terminal_writestring("\n");
    kernel_panic("CPU exception halted the system");
}
