#include "include/panic.h"
#include "include/terminal.h"

__attribute__((noreturn))
void kernel_panic(const char *message)
{
    terminal_writestring("\n\n*** NEBULA OS KERNEL PANIC ***\n");
    terminal_writestring(message);
    terminal_writestring("\nSystem halted.\n");

    __asm__ volatile ("cli");

    for (;;)
    {
        __asm__ volatile ("hlt");
    }
}
