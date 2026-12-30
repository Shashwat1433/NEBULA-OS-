#include <stddef.h>
#include <stdint.h>
#include "shell.h"
#include "keyboard.h"
#include "terminal.h"
#include "timer.h"
#include "scheduler.h"
#include "process.h"
#include "elf_loader.h"
#include "pmm.h"
#include "vfs.h"

#define INPUT_SIZE 128
#define HISTORY_SIZE 10
#define MAX_ARGS 16
#define ALIAS_COUNT 16
#define ALIAS_NAME_SIZE 32
#define PROMPT_SIZE 48

typedef struct {
    int active;
    char name[ALIAS_NAME_SIZE];
    char target[INPUT_SIZE];
} ShellAlias;

static ShellAlias shell_aliases[ALIAS_COUNT];
static char prompt_text[PROMPT_SIZE] = "NEBULA> ";
static uint32_t random_state = 0xA341316Cu;

static char input_buffer[INPUT_SIZE];
static char history[HISTORY_SIZE][INPUT_SIZE];
static char history_draft[INPUT_SIZE];

static int history_count = 0;
static int history_next = 0;
static int history_position = -1;

static size_t str_len(const char *s)
{
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

static void str_copy(char *dst, const char *src, size_t size)
{
    size_t i = 0;
    if (!size) return;

    while (src[i] && i + 1 < size) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int str_equal(const char *a, const char *b)
{
    size_t i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i]) return 0;
        i++;
    }
    return a[i] == b[i];
}

static char to_upper(char c)
{
    if (c >= 'a' && c <= 'z') return (char)(c - 32);
    return c;
}

static char to_lower(char c)
{
    if (c >= 'A' && c <= 'Z') return (char)(c + 32);
    return c;
}

static void print_u32(uint32_t n)
{
    char buf[11];
    int i = 0;

    if (!n) {
        terminal_putchar('0');
        return;
    }

    while (n) {
        buf[i++] = (char)('0' + n % 10);
        n /= 10;
    }

    while (i) terminal_putchar(buf[--i]);
}

static void print_i64(int64_t n)
{
    uint64_t value;

    if (n < 0) {
        terminal_putchar('-');
        value = (uint64_t)(-(n + 1)) + 1;
    } else {
        value = (uint64_t)n;
    }

    char buf[21];
    int i = 0;

    if (!value) {
        terminal_putchar('0');
        return;
    }

    while (value) {
        buf[i++] = (char)('0' + value % 10);
        value /= 10;
    }

    while (i) terminal_putchar(buf[--i]);
}

static void print_prompt(void)
{
    terminal_writestring(prompt_text);
}

static void save_history(const char *command)
{
    if (!command[0]) return;

    if (history_count > 0) {
        int last = (history_next + HISTORY_SIZE - 1) % HISTORY_SIZE;
        if (str_equal(history[last], command)) return;
    }

    str_copy(history[history_next], command, INPUT_SIZE);
    history_next = (history_next + 1) % HISTORY_SIZE;

    if (history_count < HISTORY_SIZE)
        history_count++;
}

static void show_history(void)
{
    int oldest;
    int i;

    terminal_writestring("Command history:\n");

    if (!history_count) {
        terminal_writestring("No commands yet.\n");
        return;
    }

    oldest = (history_next - history_count + HISTORY_SIZE) % HISTORY_SIZE;

    for (i = 0; i < history_count; i++) {
        int index = (oldest + i) % HISTORY_SIZE;
        print_u32((uint32_t)(i + 1));
        terminal_writestring(". ");
        terminal_writestring(history[index]);
        terminal_putchar('\n');
    }
}

static int parse_number(const char *s, int64_t *result)
{
    uint64_t value = 0;
    uint64_t limit;
    int negative = 0;
    size_t i = 0;

    if (!s || !s[0]) return 0;

    if (s[i] == '-') {
        negative = 1;
        i++;
    } else if (s[i] == '+') {
        i++;
    }

    if (!s[i]) return 0;

    limit = negative ? 9223372036854775808ULL : 9223372036854775807ULL;

    for (; s[i]; i++) {
        uint32_t digit;

        if (s[i] < '0' || s[i] > '9') return 0;
        digit = (uint32_t)(s[i] - '0');

        if (value > (limit - digit) / 10) return 0;
        value = value * 10 + digit;
    }

    if (negative) {
        if (value == 9223372036854775808ULL)
            *result = (-9223372036854775807LL - 1);
        else
            *result = -(int64_t)value;
    } else {
        *result = (int64_t)value;
    }

    return 1;
}

/* Tokenizer supports quoted arguments. */
static int tokenize(char *text, char *argv[], int max_args)
{
    int argc = 0;
    char *p = text;

    while (*p) {
        while (*p == ' ' || *p == '\t')
            p++;

        if (!*p)
            break;

        if (argc >= max_args)
            return -1;

        if (*p == '"') {
            p++;
            argv[argc++] = p;

            while (*p && *p != '"')
                p++;

            if (!*p)
                return -1;

            *p++ = '\0';

            if (*p && *p != ' ' && *p != '\t')
                return -1;
        } else {
            argv[argc++] = p;

            while (*p && *p != ' ' && *p != '\t')
                p++;

            if (*p)
                *p++ = '\0';
        }
    }

    return argc;
}

static void runtime_worker(void *argument)
{
    (void)argument;

    for (int i = 0; i < 5; i++) {
        terminal_writestring("Runtime thread is running.\n");
        scheduler_yield();
    }
}

static void command_help(void)
{
    terminal_writestring("NEBULA OS - Available commands\n");
    terminal_writestring("--------------------------------\n");
    terminal_writestring("help                 Show commands\n");
    terminal_writestring("man <command>        Command information\n");
    terminal_writestring("info                 OS information\n");
    terminal_writestring("version              Kernel version\n");
    terminal_writestring("about                About NEBULA OS\n");
    terminal_writestring("status               System status\n");
    terminal_writestring("sysinfo              System information\n");
    terminal_writestring("meminfo              Physical memory statistics\n");
    terminal_writestring("cpuinfo              CPU information\n");
    terminal_writestring("uptime               System uptime\n");
    terminal_writestring("echo <text>          Print text\n");
    terminal_writestring("repeat <n> <text>    Repeat text\n");
    terminal_writestring("strlen <text>        String length\n");
    terminal_writestring("reverse <text>       Reverse text\n");
    terminal_writestring("upper <text>         Convert to uppercase\n");
    terminal_writestring("lower <text>         Convert to lowercase\n");
    terminal_writestring("calc <a> <op> <b>    Integer calculator\n");
    terminal_writestring("banner               Display NEBULA banner\n");
    terminal_writestring("which <command>      Find built-in command\n");
    terminal_writestring("whoami               Current identity\n");
    terminal_writestring("permissions          Security status\n");
    terminal_writestring("history              Command history\n");
    terminal_writestring("clear                Clear screen\n");
    terminal_writestring("ps                   List processes\n");
    terminal_writestring("spawn                Create runtime process\n");
    terminal_writestring("modules              List boot modules\n");
    terminal_writestring("exec <module>        Run user ELF module\n");
    terminal_writestring("cls                  Clear screen (alias)\n");
    terminal_writestring("exit                 Halt the CPU\n");
    terminal_writestring("prompt <text>        Set shell prompt\n");
    terminal_writestring("pause                Wait for a key\n");
    terminal_writestring("confirm              Confirm with y/n\n");
    terminal_writestring("alias <n> <command>  Create command alias\n");
    terminal_writestring("unalias <name>       Remove alias\n");
    terminal_writestring("aliases              List aliases\n");
    terminal_writestring("clearhistory         Clear command history\n");
    terminal_writestring("random [max]         Generate a pseudo-random number\n");
    terminal_writestring("sleep <seconds>      Wait using the system timer\n");
    terminal_writestring("ls / dir             List files\n");
    terminal_writestring("touch <file>         Create an empty file\n");
    terminal_writestring("cat <file>           Display file contents\n");
    terminal_writestring("write <file> \"text\" Replace file contents\n");
    terminal_writestring("append <file> \"text\" Append to a file\n");
    terminal_writestring("rm <file>            Delete a writable file\n");
    terminal_writestring("exists <file>        Check file existence\n");
    terminal_writestring("stat <file>          Show file information\n");
    terminal_writestring("color <0-15>         Set VGA text color\n");
}

static void command_meminfo(void)
{
    uint32_t total = pmm_get_total_pages();
    uint32_t free_pages = pmm_get_free_pages();
    uint32_t used = pmm_get_used_pages();
    uint32_t reserved = pmm_get_reserved_pages();

    terminal_writestring("Physical Memory Information\n");
    terminal_writestring("Total pages:       ");
    print_u32(total);
    terminal_writestring(" (4 KiB pages)\n");

    terminal_writestring("Free pages:        ");
    print_u32(free_pages);
    terminal_writestring(" (");
    print_u32(free_pages * 4);
    terminal_writestring(" KiB)\n");

    terminal_writestring("Used pages:        ");
    print_u32(used);
    terminal_putchar('\n');

    terminal_writestring("Reserved pages:    ");
    print_u32(reserved);
    terminal_putchar('\n');

    terminal_writestring("Allocated pages:   ");
    print_u32(used >= reserved ? used - reserved : 0);
    terminal_putchar('\n');
}

static void cpuid(uint32_t leaf, uint32_t subleaf,
                  uint32_t *a, uint32_t *b,
                  uint32_t *c, uint32_t *d)
{
    __asm__ volatile (
        "cpuid"
        : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
        : "a"(leaf), "c"(subleaf)
    );
}

static void command_cpuinfo(void)
{
    uint32_t a, b, c, d;
    uint32_t max_basic;
    uint32_t max_extended;
    char vendor[13];
    uint32_t brand_words[12];
    char brand[49];
    int i;

    cpuid(0, 0, &max_basic, &b, &c, &d);

    vendor[0] = (char)b;
    vendor[1] = (char)(b >> 8);
    vendor[2] = (char)(b >> 16);
    vendor[3] = (char)(b >> 24);
    vendor[4] = (char)d;
    vendor[5] = (char)(d >> 8);
    vendor[6] = (char)(d >> 16);
    vendor[7] = (char)(d >> 24);
    vendor[8] = (char)c;
    vendor[9] = (char)(c >> 8);
    vendor[10] = (char)(c >> 16);
    vendor[11] = (char)(c >> 24);
    vendor[12] = '\0';

    terminal_writestring("CPU Information\n");
    terminal_writestring("Vendor: ");
    terminal_writestring(vendor);
    terminal_putchar('\n');

    terminal_writestring("Maximum basic CPUID leaf: ");
    print_u32(max_basic);
    terminal_putchar('\n');

    if (max_basic >= 1) {
        cpuid(1, 0, &a, &b, &c, &d);

        terminal_writestring("Family: ");
        print_u32((a >> 8) & 0xF);
        terminal_writestring("  Model: ");
        print_u32((a >> 4) & 0xF);
        terminal_writestring("  Stepping: ");
        print_u32(a & 0xF);
        terminal_putchar('\n');

        terminal_writestring("Logical processors: ");
        print_u32((b >> 16) & 0xFF);
        terminal_putchar('\n');
    }

    cpuid(0x80000000, 0, &max_extended, &b, &c, &d);

    if (max_extended >= 0x80000004) {
        for (i = 0; i < 3; i++) {
            cpuid(0x80000002 + (uint32_t)i, 0, &a, &b, &c, &d);
            brand_words[i * 4] = a;
            brand_words[i * 4 + 1] = b;
            brand_words[i * 4 + 2] = c;
            brand_words[i * 4 + 3] = d;
        }
        for (i = 0; i < 48; i++)
            brand[i] = ((char *)brand_words)[i];
        brand[48] = '\0';

        terminal_writestring("Model: ");
        terminal_writestring(brand);
        terminal_putchar('\n');
    }
}

static void command_sysinfo(void)
{
    terminal_writestring("NEBULA OS System Information\n");
    terminal_writestring("Operating system: NEBULA OS\n");
    terminal_writestring("Architecture:     32-bit x86\n");
    terminal_writestring("Kernel:           Monolithic\n");
    terminal_writestring("Memory manager:   PMM + VMM\n");
    terminal_writestring("Scheduler:        Enabled\n");
    terminal_writestring("System calls:     Enabled\n");
    terminal_writestring("ELF loader:       Enabled\n");
    terminal_writestring("Timer:            PIT\n");
}

static void command_status(void)
{
    terminal_writestring("NEBULA OS Status\n");
    terminal_writestring("Uptime: ");
    print_u32(timer_get_ticks() / 100);
    terminal_writestring(" seconds\n");

    terminal_writestring("Current process PID: ");
    print_u32(process_get_current_pid());
    terminal_putchar('\n');

    terminal_writestring("Timer ticks: ");
    print_u32(timer_get_ticks());
    terminal_putchar('\n');

    terminal_writestring("PMM free pages: ");
    print_u32(pmm_get_free_pages());
    terminal_putchar('\n');
}

static void command_man(const char *name)
{
    if (str_equal(name, "help"))
        terminal_writestring("help: Display the list of available shell commands.\n");
    else if (str_equal(name, "meminfo"))
        terminal_writestring("meminfo: Display PMM physical memory page statistics.\n");
    else if (str_equal(name, "cpuinfo"))
        terminal_writestring("cpuinfo: Display processor information using CPUID.\n");
    else if (str_equal(name, "sysinfo"))
        terminal_writestring("sysinfo: Display NEBULA kernel subsystem information.\n");
    else if (str_equal(name, "uptime"))
        terminal_writestring("uptime: Display seconds since PIT timer initialization.\n");
    else if (str_equal(name, "calc"))
        terminal_writestring("calc: Usage: calc <integer> <+|-|*|/|%> <integer>\n");
    else if (str_equal(name, "repeat"))
        terminal_writestring("repeat: Usage: repeat <count 1-20> <text>\n");
    else if (str_equal(name, "alias"))
        terminal_writestring("alias: Usage: alias <name> <built-in command and arguments>\n");
    else if (str_equal(name, "sleep"))
        terminal_writestring("sleep: Usage: sleep <seconds 0-3600>\n");
    else if (str_equal(name, "color"))
        terminal_writestring("color: Usage: color <VGA color number 0-15>\n");
    else if (str_equal(name, "prompt"))
        terminal_writestring("prompt: Set the shell prompt; prompt alone restores the default.\n");
    else if (str_equal(name, "exec"))
        terminal_writestring("exec: Load and execute a boot ELF module by name.\n");
    else if (str_equal(name, "ls") || str_equal(name, "dir"))
        terminal_writestring("ls: List files from initrd and writable RAMFS.\n");
    else if (str_equal(name, "touch"))
        terminal_writestring("touch: Usage: touch <file>. Create an empty writable file.\n");
    else if (str_equal(name, "cat"))
        terminal_writestring("cat: Usage: cat <file>. Display file contents.\n");
    else if (str_equal(name, "write"))
        terminal_writestring("write: Usage: write <file> \"text\". Replace or create file contents.\n");
    else if (str_equal(name, "append"))
        terminal_writestring("append: Usage: append <file> \"text\". Append text to a file.\n");
    else if (str_equal(name, "rm") || str_equal(name, "delete"))
        terminal_writestring("rm: Usage: rm <file>. Delete a writable RAMFS file.\n");
    else if (str_equal(name, "exists"))
        terminal_writestring("exists: Usage: exists <file>. Check whether a file exists.\n");
    else if (str_equal(name, "stat"))
        terminal_writestring("stat: Usage: stat <file>. Display file size and storage type.\n");
    else
        terminal_writestring("No manual entry for that command.\n");
}

static int is_builtin(const char *name)
{
    static const char *commands[] = {
        "help", "man", "info", "version", "about", "status",
        "sysinfo", "meminfo", "cpuinfo", "uptime", "echo",
        "repeat", "strlen", "reverse", "upper", "lower",
        "calc", "banner", "which", "whoami", "permissions",
        "history", "clear", "cls", "ps", "spawn", "modules", "exec",
        "exit", "prompt", "pause", "confirm", "alias", "unalias",
        "aliases", "clearhistory", "random", "sleep", "color",
"ls", "dir", "touch", "cat", "write", "append", "rm",
"delete", "exists", "stat"
    };

    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++)
        if (str_equal(name, commands[i])) return 1;

    return 0;
}

static int alias_find(const char *name)
{
    for (int i = 0; i < ALIAS_COUNT; i++)
        if (shell_aliases[i].active &&
            str_equal(shell_aliases[i].name, name))
            return i;

    return -1;
}

static void command_aliases(void)
{
    int found = 0;

    for (int i = 0; i < ALIAS_COUNT; i++) {
        if (!shell_aliases[i].active)
            continue;

        terminal_writestring(shell_aliases[i].name);
        terminal_writestring(" = ");
        terminal_writestring(shell_aliases[i].target);
        terminal_putchar('\n');
        found = 1;
    }

    if (!found)
        terminal_writestring("No aliases defined.\n");
}


static int fs_find_file(const char *name, vfs_file_info_t *result)
{
    uint32_t count = vfs_file_count();

    for (uint32_t i = 0; i < count; i++) {
        vfs_file_info_t info;
        if (vfs_file_get(i, &info) != 0)
            continue;

        size_t j = 0;
        while (info.name[j] && name[j] &&
               info.name[j] == name[j])
            j++;

        if (info.name[j] == '\0' && name[j] == '\0') {
            if (result) *result = info;
            return 1;
        }
    }

    return 0;
}

static void fs_list(void)
{
    uint32_t count = vfs_file_count();

    terminal_writestring("Name                         Size       Type\n");
    terminal_writestring("------------------------------------------------\n");

    for (uint32_t i = 0; i < count; i++) {
        vfs_file_info_t info;
        if (vfs_file_get(i, &info) != 0)
            continue;

        terminal_writestring(info.name);
        size_t length = str_len(info.name);
        while (length++ < 29) terminal_putchar(' ');

        print_u32(info.size);
        terminal_writestring(" bytes   ");
        terminal_writestring(info.writable ? "RAMFS\n" : "INITRD\n");
    }

    terminal_writestring("Total files: ");
    print_u32(count);
    terminal_putchar('\n');
}

static void fs_cat(const char *name)
{
    vfs_file_info_t info;
    uint8_t buffer[128];

    if (!fs_find_file(name, &info)) {
        terminal_writestring("File not found.\n");
        return;
    }

    for (uint32_t offset = 0; offset < info.size; ) {
        uint32_t amount = info.size - offset;
        if (amount > sizeof(buffer)) amount = sizeof(buffer);

        if (vfs_read(name, offset, buffer, amount) != 0) {
            terminal_writestring("File read failed.\n");
            return;
        }

        for (uint32_t i = 0; i < amount; i++)
            terminal_putchar((char)buffer[i]);

        offset += amount;
    }

    terminal_putchar('\n');
}

static void execute_command(char *line)
{
    char command[INPUT_SIZE];
    char raw_args[INPUT_SIZE];
    char args[INPUT_SIZE];
    char *argv[MAX_ARGS];
    char *p;
    int argc;
    int alias_index;
    size_t n;
    char expanded_line[INPUT_SIZE];

    p = line;
    while (*p == ' ' || *p == '\t') p++;

    if (!*p) return;

    n = 0;
    while (p[n] && p[n] != ' ' && p[n] != '\t' && n < INPUT_SIZE - 1) {
        command[n] = p[n];
        n++;
    }
    command[n] = '\0';

    for (size_t i = 0; command[i]; i++)
        command[i] = to_lower(command[i]);

    p += n;
    while (*p == ' ' || *p == '\t') p++;

    str_copy(raw_args, p, sizeof(raw_args));
    str_copy(args, p, sizeof(args));

    argc = tokenize(args, argv, MAX_ARGS);
    if (argc < 0) {
        terminal_writestring(
            "Invalid arguments: too many arguments or unterminated quote.\n");
        return;
    }

    alias_index = alias_find(command);
    if (alias_index >= 0) {
        size_t target_len = str_len(shell_aliases[alias_index].target);
        size_t args_len = str_len(raw_args);

        if (target_len + (args_len ? args_len + 1 : 0) >= INPUT_SIZE) {
            terminal_writestring("Alias expansion is too long.\n");
            return;
        }

        str_copy(expanded_line, shell_aliases[alias_index].target,
                 sizeof(expanded_line));
        if (args_len) {
            size_t pos = target_len;
            expanded_line[pos++] = ' ';
            for (size_t i = 0; i <= args_len; i++)
                expanded_line[pos + i] = raw_args[i];
        }

        execute_command(expanded_line);
        return;
    }

    if (str_equal(command, "ls") || str_equal(command, "dir")) {
        if (argc != 0) terminal_writestring("Usage: ls\n");
        else fs_list();
    }
    else if (str_equal(command, "touch")) {
        if (argc != 1) terminal_writestring("Usage: touch <filename>\n");
        else if (fs_find_file(argv[0], 0))
            terminal_writestring("File already exists.\n");
        else if (vfs_create(argv[0]) != 0)
            terminal_writestring("Could not create file.\n");
        else terminal_writestring("File created.\n");
    }
    else if (str_equal(command, "cat")) {
        if (argc != 1) terminal_writestring("Usage: cat <filename>\n");
        else fs_cat(argv[0]);
    }
    else if (str_equal(command, "write")) {
        if (argc != 2)
            terminal_writestring("Usage: write <filename> \"text\"\n");
        else if (vfs_write(argv[0], argv[1], (uint32_t)str_len(argv[1])) != 0)
            terminal_writestring("Write failed.\n");
        else terminal_writestring("File written.\n");
    }
    else if (str_equal(command, "append")) {
        if (argc != 2)
            terminal_writestring("Usage: append <filename> \"text\"\n");
        else if (vfs_append(argv[0], argv[1], (uint32_t)str_len(argv[1])) != 0)
            terminal_writestring("Append failed.\n");
        else terminal_writestring("Text appended.\n");
    }
    else if (str_equal(command, "rm") || str_equal(command, "delete")) {
        if (argc != 1) terminal_writestring("Usage: rm <filename>\n");
        else if (vfs_delete(argv[0]) != 0)
            terminal_writestring("Delete failed. File may be read-only or missing.\n");
        else terminal_writestring("File deleted.\n");
    }
    else if (str_equal(command, "exists")) {
        if (argc != 1) terminal_writestring("Usage: exists <filename>\n");
        else terminal_writestring(fs_find_file(argv[0], 0) ?
                                  "File exists.\n" : "File not found.\n");
    }
    else if (str_equal(command, "stat")) {
        vfs_file_info_t info;
        if (argc != 1) terminal_writestring("Usage: stat <filename>\n");
        else if (!fs_find_file(argv[0], &info))
            terminal_writestring("File not found.\n");
        else {
            terminal_writestring("Name: ");
            terminal_writestring(info.name);
            terminal_writestring("\nSize: ");
            print_u32(info.size);
            terminal_writestring(" bytes\nStorage: ");
            terminal_writestring(info.writable ? "RAMFS (writable)\n" : "INITRD (read-only)\n");
        }
    }
    else if (str_equal(command, "help")) {
        command_help();
    }
    else if (str_equal(command, "man")) {
        if (argc != 1) terminal_writestring("Usage: man <command>\n");
        else {
            for (size_t i = 0; argv[0][i]; i++)
                argv[0][i] = to_lower(argv[0][i]);
            command_man(argv[0]);
        }
    }
    else if (str_equal(command, "which")) {
        if (argc != 1) {
            terminal_writestring("Usage: which <command>\n");
        } else {
            for (size_t i = 0; argv[0][i]; i++)
                argv[0][i] = to_lower(argv[0][i]);
            if (is_builtin(argv[0])) {
            terminal_writestring(argv[0]);
            terminal_writestring(": NEBULA built-in command\n");
            } else {
                terminal_writestring(argv[0]);
                terminal_writestring(": command not found\n");
            }
        }
    }
    else if (str_equal(command, "alias")) {
        char name[ALIAS_NAME_SIZE];
        char target[INPUT_SIZE];
        char target_name[INPUT_SIZE];
        char *target_start;
        size_t name_len;
        size_t target_name_len = 0;
        int slot = -1;

        if (argc < 2) {
            terminal_writestring("Usage: alias <name> <built-in command and arguments>\n");
        } else {
            for (size_t i = 0; argv[0][i]; i++)
                argv[0][i] = to_lower(argv[0][i]);

            name_len = str_len(argv[0]);
            if (name_len == 0 || name_len >= ALIAS_NAME_SIZE ||
                is_builtin(argv[0])) {
                terminal_writestring("Invalid alias name.\n");
            } else {
                target_start = raw_args;
                while (*target_start && *target_start != ' ' &&
                       *target_start != '\t')
                    target_start++;
                while (*target_start == ' ' || *target_start == '\t')
                    target_start++;

                str_copy(target, target_start, sizeof(target));
                while (target_start[target_name_len] &&
                       target_start[target_name_len] != ' ' &&
                       target_start[target_name_len] != '\t' &&
                       target_name_len < INPUT_SIZE - 1) {
                    target_name[target_name_len] =
                        to_lower(target_start[target_name_len]);
                    target_name_len++;
                }
                target_name[target_name_len] = '\0';

                if (!is_builtin(target_name) ||
                    alias_find(target_name) >= 0) {
                    terminal_writestring("Alias target must be a built-in command.\n");
                } else {
                    slot = alias_find(argv[0]);
                    if (slot < 0) {
                        for (int i = 0; i < ALIAS_COUNT; i++)
                            if (!shell_aliases[i].active) {
                                slot = i;
                                break;
                            }
                    }

                    if (slot < 0) {
                        terminal_writestring("Alias table is full.\n");
                    } else {
                        str_copy(name, argv[0], sizeof(name));
                        shell_aliases[slot].active = 1;
                        str_copy(shell_aliases[slot].name, name,
                                 sizeof(shell_aliases[slot].name));
                        str_copy(shell_aliases[slot].target, target,
                                 sizeof(shell_aliases[slot].target));
                        terminal_writestring("Alias saved.\n");
                    }
                }
            }
        }
    }
    else if (str_equal(command, "unalias")) {
        int index;

        if (argc != 1) {
            terminal_writestring("Usage: unalias <name>\n");
        } else {
            for (size_t i = 0; argv[0][i]; i++)
                argv[0][i] = to_lower(argv[0][i]);

            index = alias_find(argv[0]);
            if (index < 0) {
                terminal_writestring("Alias not found.\n");
            } else {
                shell_aliases[index].active = 0;
                terminal_writestring("Alias removed.\n");
            }
        }
    }
    else if (str_equal(command, "aliases")) {
        command_aliases();
    }
    else if (str_equal(command, "clearhistory")) {
        history_count = 0;
        history_next = 0;
        history_position = -1;
        history_draft[0] = '\0';
        terminal_writestring("Command history cleared.\n");
    }
    else if (str_equal(command, "cls") || str_equal(command, "clear")) {
        terminal_clear();
    }
    else if (str_equal(command, "exit")) {
        terminal_writestring("NEBULA OS halted. You may close the emulator.\n");
        __asm__ volatile ("cli");
        for (;;)
            __asm__ volatile ("hlt");
    }
    else if (str_equal(command, "prompt")) {
        size_t prompt_len = str_len(raw_args);

        if (prompt_len == 0) {
            str_copy(prompt_text, "NEBULA> ", sizeof(prompt_text));
        } else if (prompt_len + 2 > sizeof(prompt_text)) {
            terminal_writestring("Prompt is too long (maximum 45 characters).\n");
        } else {
            str_copy(prompt_text, raw_args, sizeof(prompt_text));
            prompt_text[prompt_len] = ' ';
            prompt_text[prompt_len + 1] = '\0';
        }
    }
    else if (str_equal(command, "pause")) {
        terminal_writestring("Press any key to continue...");
        (void)keyboard_getkey();
        terminal_putchar('\n');
    }
    else if (str_equal(command, "confirm")) {
        int key;

        terminal_writestring("Continue? (y/n): ");
        for (;;) {
            key = keyboard_getkey();
            if (key == 'y' || key == 'Y') {
                terminal_writestring("Yes\n");
                break;
            }
            if (key == 'n' || key == 'N') {
                terminal_writestring("No\n");
                break;
            }
        }
    }
    else if (str_equal(command, "color")) {
        int64_t color;

        if (argc != 1 || !parse_number(argv[0], &color) ||
            color < 0 || color > 15) {
            terminal_writestring("Usage: color <0-15>\n");
        } else {
            terminal_set_color((uint8_t)color);
            terminal_clear();
            terminal_writestring("VGA text color changed.\n");
        }
    }
    else if (str_equal(command, "random")) {
        uint32_t value;

        if (argc > 1) {
            terminal_writestring("Usage: random [max]\n");
        } else {
            random_state ^= timer_get_ticks() + 0x9E3779B9u;
            if (random_state == 0)
                random_state = 0xA341316Cu;

            random_state ^= random_state << 13;
            random_state ^= random_state >> 17;
            random_state ^= random_state << 5;
            value = random_state;

            if (argc == 1) {
                int64_t maximum;
                if (!parse_number(argv[0], &maximum) ||
                    maximum < 1 || maximum > 2147483647LL) {
                    terminal_writestring("Usage: random [max], max 1-2147483647\n");
                    return;
                }
                value %= (uint32_t)maximum;
            }

            print_u32(value);
            terminal_putchar('\n');
        }
    }
    else if (str_equal(command, "sleep")) {
        int64_t seconds;

        if (argc != 1 || !parse_number(argv[0], &seconds) ||
            seconds < 0 || seconds > 3600) {
            terminal_writestring("Usage: sleep <seconds 0-3600>\n");
        } else {
            uint32_t start = timer_get_ticks();
            uint32_t wait_ticks = (uint32_t)seconds * 100u;

            while ((uint32_t)(timer_get_ticks() - start) < wait_ticks)
                __asm__ volatile ("sti; hlt" ::: "memory");
        }
    }
    else if (str_equal(command, "spawn")) {
        if (process_create("runtime-worker", runtime_worker, 0) < 0)
            terminal_writestring("Thread creation failed.\n");
        else
            terminal_writestring("Runtime process created.\n");
    }
    else if (str_equal(command, "ps")) {
        process_list();
    }
    else if (str_equal(command, "modules")) {
        elf_loader_list();
    }
    else if (str_equal(command, "exec")) {
        if (argc != 1)
            terminal_writestring("Usage: exec <module>\n");
        else
            elf_loader_execute(argv[0]);
    }
    else if (str_equal(command, "info")) {
        terminal_writestring("NEBULA OS\n");
        terminal_writestring("Architecture: 32-bit x86\n");
        terminal_writestring("Kernel: Monolithic kernel\n");
        terminal_writestring("Status: Running\n");
    }
    else if (str_equal(command, "version")) {
        terminal_writestring("NEBULA OS Kernel v0.1\n");
    }
    else if (str_equal(command, "about")) {
        terminal_writestring("NEBULA OS - Experimental 32-bit operating system.\n");
        terminal_writestring("Built as a learning and development project.\n");
    }
    else if (str_equal(command, "status")) {
        command_status();
    }
    else if (str_equal(command, "sysinfo")) {
        command_sysinfo();
    }
    else if (str_equal(command, "meminfo")) {
        command_meminfo();
    }
    else if (str_equal(command, "cpuinfo")) {
        command_cpuinfo();
    }
    else if (str_equal(command, "uptime")) {
        terminal_writestring("System uptime: ");
        print_u32(timer_get_ticks() / 100);
        terminal_writestring(" seconds\n");
    }
    else if (str_equal(command, "echo")) {
        terminal_writestring(raw_args);
        terminal_putchar('\n');
    }
    else if (str_equal(command, "repeat")) {
        int64_t count;

        if (argc < 2 || !parse_number(argv[0], &count) || count < 1 || count > 20) {
            terminal_writestring("Usage: repeat <count 1-20> <text>\n");
        } else {
            for (int64_t i = 0; i < count; i++) {
                for (int j = 1; j < argc; j++) {
                    if (j > 1) terminal_putchar(' ');
                    terminal_writestring(argv[j]);
                }
                terminal_putchar('\n');
            }
        }
    }
    else if (str_equal(command, "strlen")) {
        if (argc < 1) {
            terminal_writestring("Usage: strlen <text>\n");
        } else {
            terminal_writestring("Length: ");
            print_u32((uint32_t)str_len(raw_args));
            terminal_writestring(" byte(s)\n");
        }
    }
    else if (str_equal(command, "reverse")) {
        size_t len = str_len(raw_args);

        if (!len) {
            terminal_writestring("Usage: reverse <text>\n");
        } else {
            for (size_t i = len; i > 0; i--)
                terminal_putchar(raw_args[i - 1]);
            terminal_putchar('\n');
        }
    }
    else if (str_equal(command, "upper") || str_equal(command, "lower")) {
        int upper = str_equal(command, "upper");

        if (!raw_args[0]) {
            terminal_writestring("Usage: ");
            terminal_writestring(command);
            terminal_writestring(" <text>\n");
        } else {
            for (size_t i = 0; raw_args[i]; i++)
                raw_args[i] = upper ? to_upper(raw_args[i]) : to_lower(raw_args[i]);

            terminal_writestring(raw_args);
            terminal_putchar('\n');
        }
    }
    else if (str_equal(command, "calc")) {
        int64_t a, b, result;
        char op;

        if (argc != 3 || !parse_number(argv[0], &a) ||
            !parse_number(argv[2], &b) || str_len(argv[1]) != 1) {
            terminal_writestring("Usage: calc <integer> <+|-|*|/|%> <integer>\n");
        } else {
            op = argv[1][0];

            if (op == '+' || op == '-' || op == '*') {
                int overflow = 0;
                if (op == '+')
                    overflow = __builtin_add_overflow(a, b, &result);
                else if (op == '-')
                    overflow = __builtin_sub_overflow(a, b, &result);
                else
                    overflow = __builtin_mul_overflow(a, b, &result);

                if (overflow) {
                    terminal_writestring("Error: integer overflow.\n");
                    return;
                }
            }
            else if (op == '/' || op == '%') {
                if (b == 0) {
                    terminal_writestring("Error: division by zero.\n");
                    return;
                }
                if (a == (-9223372036854775807LL - 1) && b == -1) {
                    terminal_writestring("Error: integer overflow.\n");
                    return;
                }
                result = op == '/' ? a / b : a % b;
            } else {
                terminal_writestring("Unsupported operator. Use + - * / %.\n");
                return;
            }

            print_i64(a);
            terminal_putchar(' ');
            terminal_putchar(op);
            terminal_putchar(' ');
            print_i64(b);
            terminal_writestring(" = ");
            print_i64(result);
            terminal_putchar('\n');
        }
    }
    else if (str_equal(command, "banner")) {
        terminal_writestring(" _   _ _____ ____  _   _ _        _\n");
        terminal_writestring("| \\ | | ____| __ )| | | | |      / \\\n");
        terminal_writestring("|  \\| |  _| |  _ \\| | | | |     / _ \\\n");
        terminal_writestring("| |\\  | |___| |_) | |_| | |___ / ___ \\\n");
        terminal_writestring("|_| \\_|_____|____/ \\___/|_____/_/   \\_\\\n");
        terminal_writestring("          NEBULA OS\n");
    }
    else if (str_equal(command, "whoami")) {
        terminal_writestring("NEBULA kernel (single-user prototype)\n");
    }
    else if (str_equal(command, "permissions")) {
        terminal_writestring("Security status:\n");
        terminal_writestring("User authentication: Not implemented\n");
        terminal_writestring("Role-based access: Not implemented\n");
        terminal_writestring("Filesystem permissions: Not implemented\n");
    }
    else if (str_equal(command, "history")) {
        show_history();
    }
    else if (command[0] != '\0') {
        terminal_writestring("Unknown command. Type help.\n");
    }
}

static void erase_input(size_t length)
{
    while (length > 0) {
        terminal_putchar('\b');
        length--;
    }
}

static void load_history(int direction, size_t *length)
{
    int index;

    if (!history_count) return;

    if (direction < 0) {
        if (history_position == -1) {
            str_copy(history_draft, input_buffer, INPUT_SIZE);
            history_position = 0;
        } else if (history_position < history_count - 1) {
            history_position++;
        } else {
            return;
        }
    } else {
        if (history_position == -1) return;

        if (history_position == 0)
            history_position = -1;
        else
            history_position--;
    }

    erase_input(*length);

    if (history_position == -1) {
        str_copy(input_buffer, history_draft, INPUT_SIZE);
    } else {
        index = history_next - 1 - history_position;
        while (index < 0) index += HISTORY_SIZE;
        str_copy(input_buffer, history[index], INPUT_SIZE);
    }

    *length = str_len(input_buffer);
    terminal_writestring(input_buffer);
}

void shell_run(void)
{
    size_t length = 0;

    input_buffer[0] = '\0';

    terminal_writestring("\nNEBULA Shell started.\n");
    print_prompt();

    for (;;) {
        int key;

        scheduler_reap();
        process_reap();

        key = keyboard_getkey();

        if (key == KEY_UP) {
            load_history(-1, &length);
            continue;
        }

        if (key == KEY_DOWN) {
            load_history(1, &length);
            continue;
        }

        if (key == KEY_LEFT || key == KEY_RIGHT || key > 255)
            continue;

        char c = (char)key;

        if (c == '\0' || c == '\t')
            continue;

        if (c == '\b') {
            if (length > 0) {
                length--;
                input_buffer[length] = '\0';
                terminal_putchar('\b');
            }
            continue;
        }

        if (c == '\n') {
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

        if (length < INPUT_SIZE - 1) {
            input_buffer[length++] = c;
            input_buffer[length] = '\0';
            terminal_putchar(c);
        }
    }
}
