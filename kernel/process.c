#include <stdint.h>

#include "include/process.h"
#include "include/scheduler.h"
#include "include/terminal.h"
#include "include/heap.h"
#include "include/vmm.h"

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
    vmm_address_space_t *address_space;
    uint8_t user_process;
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

static process_t *find_free_process(void)
{
    for (int i = 0; i < PROCESS_MAX; i++) {
        if (processes[i].state == PROCESS_UNUSED)
            return &processes[i];
    }

    return 0;
}

static process_t *find_process_by_tid(uint32_t tid)
{
    for (int i = 0; i < PROCESS_MAX; i++) {
        if (processes[i].state != PROCESS_UNUSED &&
            processes[i].tid == tid)
            return &processes[i];
    }

    return 0;
}

void process_initialize(void)
{
    for (int i = 0; i < PROCESS_MAX; i++) {
        processes[i].state = PROCESS_UNUSED;
        processes[i].address_space = 0;
        processes[i].user_process = 0;
    }

    next_pid = 1;
}

uint32_t process_get_current_pid(void)
{
    uint32_t tid = scheduler_get_current_id();

    if (!tid)
        return 0;

    process_t *process = find_process_by_tid(tid);

    if (!process || process->state == PROCESS_TERMINATED)
        return 0;

    return process->pid;
}

static void process_start(void *argument)
{
    process_t *process = (process_t *)argument;

    process->state = PROCESS_RUNNING;
    process->entry(process->argument);

    process_exit_current(0);
}

int process_create(
    const char *name,
    void (*entry)(void *),
    void *argument)
{
    if (!entry)
        return -1;

    process_t *process = find_free_process();

    if (!process)
        return -1;

    process->pid = next_pid++;
    process->parent_pid = process_get_current_pid();
    process->exit_code = 0;
    process->state = PROCESS_READY;
    process->entry = entry;
    process->argument = argument;
    process->address_space = 0;
    process->user_process = 0;
    copy_name(process->name, name);

    int tid = scheduler_create_thread(process_start, process);

    if (tid < 0) {
        process->state = PROCESS_UNUSED;
        return -1;
    }

    process->tid = (uint32_t)tid;
    return (int)process->pid;
}

int process_create_user(
    const char *name,
    uint32_t entry,
    uint32_t user_stack,
    vmm_address_space_t *address_space)
{
    if (!entry || !user_stack || !address_space ||
        !address_space->directory)
        return -1;

    process_t *process = find_free_process();

    if (!process)
        return -1;

    process->pid = next_pid++;
    process->parent_pid = process_get_current_pid();
    process->exit_code = 0;
    process->state = PROCESS_READY;
    process->entry = 0;
    process->argument = 0;
    process->address_space = address_space;
    process->user_process = 1;
    copy_name(process->name, name);

    int tid = scheduler_create_user_thread(
        entry,
        user_stack,
        address_space
    );

    if (tid < 0) {
        process->state = PROCESS_UNUSED;
        process->address_space = 0;
        return -1;
    }

    process->tid = (uint32_t)tid;
    return (int)process->pid;
}

void process_exit_current(int exit_code)
{
    uint32_t tid = scheduler_get_current_id();
    process_t *process = find_process_by_tid(tid);

    if (!process)
        return;

    process->exit_code = exit_code;
    process->state = PROCESS_TERMINATED;

    scheduler_exit();
}


void process_reap(void)
{
    for (int i = 0; i < PROCESS_MAX; i++)
    {
        process_t *process = &processes[i];

        if (process->state != PROCESS_TERMINATED)
            continue;

        if (process->user_process && process->address_space)
        {
            if (vmm_address_space_current() == process->address_space)
                continue;

            vmm_address_space_destroy(process->address_space);

            if (process->address_space->directory)
                continue;

            kfree(process->address_space);
        }

        process->address_space = 0;
        process->user_process = 0;
        process->entry = 0;
        process->argument = 0;
        process->state = PROCESS_UNUSED;
    }
}

void process_list(void)
{
    uint32_t current_tid = scheduler_get_current_id();

    terminal_writestring("PID  PPID  TID  STATE       TYPE  NAME\n");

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

        if (p->state == PROCESS_TERMINATED)
            terminal_writestring("TERMINATED  ");
        else if (p->tid == current_tid)
            terminal_writestring("RUNNING     ");
        else
            terminal_writestring("READY       ");

        terminal_writestring(p->user_process ? "USER   " : "KERNEL ");
        terminal_writestring(p->name);
        terminal_putchar('\n');
    }
}
