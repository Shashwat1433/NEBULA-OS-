#include <stdint.h>
#include "include/process.h"
#include "include/scheduler.h"
#include "include/terminal.h"

#define PROCESS_MAX 16
#define PROCESS_NAME_SIZE 24

typedef enum {
    PROCESS_UNUSED,
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_TERMINATED
} process_state_t;

typedef struct {
    uint32_t pid;
    uint32_t tid;
    uint32_t parent_pid;
    int exit_code;
    process_state_t state;
    char name[PROCESS_NAME_SIZE];
    void (*entry)(void *);
    void *argument;
} process_t;

static process_t processes[PROCESS_MAX];
static uint32_t next_pid = 1;

static void print_number(uint32_t number)
{
    char buffer[11];
    int i = 0;

    if (!number) {
        terminal_putchar('0');
        return;
    }

    while (number) {
        buffer[i++] = '0' + number % 10;
        number /= 10;
    }

    while (i)
        terminal_putchar(buffer[--i]);
}

static void copy_name(char *dest, const char *src)
{
    uint32_t i = 0;

    if (!src)
        src = "process";

    while (src[i] && i < PROCESS_NAME_SIZE - 1) {
        dest[i] = src[i];
        i++;
    }

    dest[i] = '\0';
}

void process_initialize(void)
{
    for (int i = 0; i < PROCESS_MAX; i++)
        processes[i].state = PROCESS_UNUSED;

    next_pid = 1;
}

uint32_t process_get_current_pid(void)
{
    uint32_t tid = scheduler_get_current_id();

    if (tid == 0)
        return 0;

    for (int i = 0; i < PROCESS_MAX; i++) {
        if (processes[i].state != PROCESS_UNUSED &&
            processes[i].tid == tid)
            return processes[i].pid;
    }

    return 0;
}

static void process_start(void *argument)
{
    process_t *process = (process_t *)argument;

    process->state = PROCESS_RUNNING;
    process->entry(process->argument);
    process->exit_code = 0;
    process->state = PROCESS_TERMINATED;
}

int process_create(const char *name,
                   void (*entry)(void *),
                   void *argument)
{
    if (!entry)
        return -1;

    process_t *process = 0;

    for (int i = 0; i < PROCESS_MAX; i++) {
        if (processes[i].state == PROCESS_UNUSED ||
            processes[i].state == PROCESS_TERMINATED) {
            process = &processes[i];
            break;
        }
    }

    if (!process)
        return -1;

    process->pid = next_pid++;
    process->parent_pid = process_get_current_pid();
    process->exit_code = 0;
    process->state = PROCESS_READY;
    process->entry = entry;
    process->argument = argument;
    copy_name(process->name, name);

    int tid = scheduler_create_thread(process_start, process);

    if (tid < 0) {
        process->state = PROCESS_UNUSED;
        return -1;
    }

    process->tid = (uint32_t)tid;
    return (int)process->pid;
}

void process_list(void)
{
    terminal_writestring("PID  PPID  TID  STATE       NAME\n");

    for (int i = 0; i < PROCESS_MAX; i++) {
        process_t *p = &processes[i];

        if (p->state == PROCESS_UNUSED)
            continue;

        print_number(p->pid);
        terminal_writestring("    ");
        print_number(p->parent_pid);
        terminal_writestring("     ");
        print_number(p->tid);
        terminal_writestring("    ");

        if (p->state == PROCESS_READY)
            terminal_writestring("READY       ");
        else if (p->state == PROCESS_RUNNING)
            terminal_writestring("RUNNING     ");
        else
            terminal_writestring("TERMINATED  ");

        terminal_writestring(p->name);
        terminal_putchar('\n');
    }
}
