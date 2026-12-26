#include <stddef.h>
#include "include/shell.h"
#include "include/keyboard.h"
#include "include/terminal.h"

static char input_buffer[128];

static int string_equal(const char *a, const char *b)
{
    size_t i = 0;

    while (a[i] && b[i])
    {
        if (a[i] != b[i])
            return 0;
        i++;
    }

    return a[i] == b[i];
}

static void print_prompt(void)
{
    terminal_writestring("NEBULA> ");
}

static void execute_command(const char *command)
{
    if (string_equal(command, "help"))
    {
        terminal_writestring("Available commands:\n");
        terminal_writestring("help  - Show commands\n");
        terminal_writestring("clear - Clear screen\n");
        terminal_writestring("info  - OS information\n");
    }
    else if (string_equal(command, "clear"))
    {
        terminal_clear();
    }
    else if (string_equal(command, "info"))
    {
        terminal_writestring("NEBULA OS\n");
        terminal_writestring("Architecture: 32-bit x86\n");
        terminal_writestring("Kernel: Monolithic kernel\n");
        terminal_writestring("Status: Running\n");
    }
    else if (command[0] != '\0')
    {
        terminal_writestring("Unknown command. Type help.\n");
    }
}

void shell_run(void)
{
    size_t length = 0;

    terminal_writestring("\nNEBULA Shell started.\n");
    print_prompt();

    for (;;)
    {
        char c = keyboard_getchar();

        if (c == '\0' || c == '\t')
            continue;

        if (c == '\b')
        {
            if (length > 0)
            {
                length--;
                input_buffer[length] = '\0';
                terminal_putchar('\b');
            }
            continue;
        }

        if (c == '\n')
        {
            terminal_putchar('\n');
            input_buffer[length] = '\0';

            execute_command(input_buffer);

            length = 0;
            input_buffer[0] = '\0';
            print_prompt();
            continue;
        }

        if (length < sizeof(input_buffer) - 1)
        {
            input_buffer[length++] = c;
            input_buffer[length] = '\0';
            terminal_putchar(c);
        }
    }
}
