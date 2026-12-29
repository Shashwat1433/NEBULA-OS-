#include <stddef.h>
#include <stdint.h>
#include "include/shell.h"
#include "include/keyboard.h"
#include "include/terminal.h"
#include "include/timer.h"
#include "include/scheduler.h"
#include "include/process.h"
#include "include/elf_loader.h"

#define INPUT_SIZE 128
#define HISTORY_SIZE 10

static char input_buffer[INPUT_SIZE];
static char history[HISTORY_SIZE][INPUT_SIZE];
static char history_draft[INPUT_SIZE];

static int history_count = 0;
static int history_next = 0;
static int history_position = -1;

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

static void string_copy(char *dest, const char *src)
{
    size_t i = 0;

    while (src[i] && i < INPUT_SIZE - 1)
    {
        dest[i] = src[i];
        i++;
    }

    dest[i] = '\0';
}

static size_t string_length(const char *s)
{
    size_t i = 0;

    while (s[i])
        i++;

    return i;
}

static void print_number(uint32_t number)
{
    char buffer[11];
    int i = 0;

    if (number == 0)
    {
        terminal_putchar('0');
        return;
    }

    while (number > 0)
    {
        buffer[i++] = '0' + (number % 10);
        number /= 10;
    }

    while (i > 0)
        terminal_putchar(buffer[--i]);
}

static void print_prompt(void)
{
    terminal_writestring("NEBULA> ");
}

static void save_history(const char *command)
{
    if (command[0] == '\0')
        return;

    string_copy(history[history_next], command);

    history_next = (history_next + 1) % HISTORY_SIZE;

    if (history_count < HISTORY_SIZE)
        history_count++;
}

static void show_history(void)
{
    terminal_writestring("Command history:\n");

    if (history_count == 0)
    {
        terminal_writestring("No commands yet.\n");
        return;
    }

    int oldest = (history_next - history_count + HISTORY_SIZE)
                 % HISTORY_SIZE;

    for (int i = 0; i < history_count; i++)
    {
        int index = (oldest + i) % HISTORY_SIZE;

        print_number((uint32_t)(i + 1));
        terminal_writestring(". ");
        terminal_writestring(history[index]);
        terminal_putchar('\n');
    }
}

static void runtime_worker(void *argument)
{
    (void)argument;

    for (int i = 0; i < 5; i++)
    {
        terminal_writestring("Runtime thread is running.\n");
        scheduler_yield();
    }
}

static void execute_command(char *command)
{
    char *args = command;

    while (*args && *args != ' ')
        args++;

    if (*args == ' ')
    {
        *args = '\0';
        args++;

        while (*args == ' ')
            args++;
    }

    if (string_equal(command, "help"))
    {
        terminal_writestring("Available commands:\n");
        terminal_writestring("help        - Show commands\n");
        terminal_writestring("clear       - Clear screen\n");
        terminal_writestring("info        - OS information\n");
        terminal_writestring("version     - Kernel version\n");
        terminal_writestring("about       - About NEBULA OS\n");
        terminal_writestring("uptime      - System uptime\n");
        terminal_writestring("echo <text> - Print text\n");
        terminal_writestring("whoami      - Current identity\n");
        terminal_writestring("permissions - Security status\n");
        terminal_writestring("history     - Show command history\n");
        terminal_writestring("ps          - List processes\n");
        terminal_writestring("modules     - List boot modules\n");
        terminal_writestring("exec <name> - Run a user ELF module\n");
    }
    else if (string_equal(command, "spawn"))
    {
        if (process_create("runtime-worker", runtime_worker, 0) < 0)
            terminal_writestring("Thread creation failed.\n");
        else
            terminal_writestring("Runtime process created.\n");
    }
    else if (string_equal(command, "ps"))
    {
        process_list();
    }
    else if (string_equal(command, "modules"))
    {
        elf_loader_list();
    }
    else if (string_equal(command, "exec"))
    {
        if (args[0] == '\0')
            terminal_writestring("Usage: exec <module>\n");
        else
        {
            size_t n = string_length(args);

            while (n > 0)
            {
                char c = args[n - 1];

                if ((c >= 'a' && c <= 'z') ||
                    (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') ||
                    c == '_' || c == '-' || c == '.')
                    break;

                args[--n] = '\0';
            }

            elf_loader_execute(args);
        }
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
    else if (string_equal(command, "version"))
    {
        terminal_writestring("NEBULA OS Kernel v0.1\n");
    }
    else if (string_equal(command, "about"))
    {
        terminal_writestring("NEBULA OS - Experimental 32-bit operating system.\n");
        terminal_writestring("Built as a learning and development project.\n");
    }
    else if (string_equal(command, "uptime"))
    {
        uint32_t seconds = timer_get_ticks() / 100;

        terminal_writestring("System uptime: ");
        print_number(seconds);
        terminal_writestring(" seconds\n");
    }
    else if (string_equal(command, "echo"))
    {
        terminal_writestring(args);
        terminal_putchar('\n');
    }
    else if (string_equal(command, "whoami"))
    {
        terminal_writestring("NEBULA kernel (single-user prototype)\n");
    }
    else if (string_equal(command, "permissions"))
    {
        terminal_writestring("Security status:\n");
        terminal_writestring("User authentication: Not implemented\n");
        terminal_writestring("Role-based access: Not implemented\n");
        terminal_writestring("Filesystem permissions: Not implemented\n");
    }
    else if (string_equal(command, "history"))
    {
        show_history();
    }
    else if (command[0] != '\0')
    {
        terminal_writestring("Unknown command. Type help.\n");
    }
}

static void erase_input(size_t length)
{
    while (length > 0)
    {
        terminal_putchar('\b');
        length--;
    }
}

static void load_history(int direction, size_t *length)
{
    if (history_count == 0)
        return;

    if (direction < 0)
    {
        if (history_position == -1)
        {
            string_copy(history_draft, input_buffer);
            history_position = 0;
        }
        else if (history_position < history_count - 1)
        {
            history_position++;
        }
        else
        {
            return;
        }
    }
    else
    {
        if (history_position == -1)
            return;

        if (history_position == 0)
            history_position = -1;
        else
            history_position--;
    }

    erase_input(*length);

    if (history_position == -1)
    {
        string_copy(input_buffer, history_draft);
    }
    else
    {
        int index = history_next - 1 - history_position;

        while (index < 0)
            index += HISTORY_SIZE;

        string_copy(input_buffer, history[index]);
    }

    *length = string_length(input_buffer);
    terminal_writestring(input_buffer);
}

void shell_run(void)
{
    size_t length = 0;

    input_buffer[0] = '\0';

    terminal_writestring("\nNEBULA Shell started.\n");
    print_prompt();

    for (;;)
    {
        scheduler_reap();
        process_reap();
        int key = keyboard_getkey();

        if (key == KEY_UP)
        {
            load_history(-1, &length);
            continue;
        }

        if (key == KEY_DOWN)
        {
            load_history(1, &length);
            continue;
        }

        if (key == KEY_LEFT || key == KEY_RIGHT || key > 255)
            continue;

        char c = (char)key;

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

            save_history(input_buffer);
            execute_command(input_buffer);

            length = 0;
            input_buffer[0] = '\0';
            history_draft[0] = '\0';
            history_position = -1;

            print_prompt();
            continue;
        }

        if (length < INPUT_SIZE - 1)
        {
            input_buffer[length++] = c;
            input_buffer[length] = '\0';
            terminal_putchar(c);
        }
    }
}
