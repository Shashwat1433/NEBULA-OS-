#include <stdint.h>

#include "include/scheduler.h"
#include "include/heap.h"
#include "include/panic.h"
#include "include/gdt.h"
#include "include/vmm.h"

#define THREAD_STACK_SIZE 4096U

extern uint8_t stack_top;

typedef enum {
    THREAD_READY,
    THREAD_RUNNING,
    THREAD_BLOCKED,
    THREAD_DEAD
} thread_state_t;

typedef struct thread {
    uint32_t id;
    uint32_t *stack_pointer;
    void *stack;
    void (*entry)(void *);
    void *argument;
    vmm_address_space_t *address_space;
    thread_state_t state;
    struct thread *next;
} thread_t;

static thread_t bootstrap_thread;
static thread_t *current_thread;
static thread_t *thread_tail;
static vmm_address_space_t *kernel_address_space;

static uint32_t next_thread_id = 1;
static volatile int scheduler_ready = 0;
static volatile int scheduler_running = 0;

static void thread_return_trap(void)
{
    kernel_panic("Thread returned unexpectedly!");
}

static void thread_bootstrap(void)
{
    if (!current_thread || !current_thread->entry)
        kernel_panic("Invalid thread entry!");

    current_thread->entry(current_thread->argument);
    scheduler_exit();
}

static void restore_interrupt_flags(uint32_t flags)
{
    __asm__ volatile("pushl %0; popfl" :: "r"(flags) : "memory");
}

void scheduler_initialize(void)
{
    if (scheduler_ready)
        return;

    kernel_address_space = vmm_address_space_current();

    bootstrap_thread.id = 0;
    bootstrap_thread.stack_pointer = 0;
    bootstrap_thread.stack = 0;
    bootstrap_thread.entry = 0;
    bootstrap_thread.argument = 0;
    bootstrap_thread.address_space = 0;
    bootstrap_thread.state = THREAD_RUNNING;
    bootstrap_thread.next = &bootstrap_thread;

    current_thread = &bootstrap_thread;
    thread_tail = &bootstrap_thread;

    gdt_set_kernel_stack((uint32_t)(uintptr_t)&stack_top);

    next_thread_id = 1;
    scheduler_running = 0;
    scheduler_ready = 1;
}

int scheduler_create_thread(void (*entry)(void *), void *argument)
{
    if (!scheduler_ready || !entry)
        return -1;

    uint32_t flags;
    __asm__ volatile("pushfl; popl %0; cli"
                     : "=r"(flags) :: "memory");

    if (scheduler_running && current_thread != &bootstrap_thread) {
        restore_interrupt_flags(flags);
        return -1;
    }

    thread_t *thread = kmalloc(sizeof(thread_t));
    if (!thread) {
        restore_interrupt_flags(flags);
        return -1;
    }

    void *stack = kmalloc(THREAD_STACK_SIZE);
    if (!stack) {
        kfree(thread);
        restore_interrupt_flags(flags);
        return -1;
    }

    uintptr_t top =
        ((uintptr_t)stack + THREAD_STACK_SIZE) & ~(uintptr_t)0xF;

    uint32_t *sp = (uint32_t *)top;

    *--sp = (uint32_t)(uintptr_t)thread_return_trap;
    *--sp = 0x202;
    *--sp = 0x08;
    *--sp = (uint32_t)(uintptr_t)thread_bootstrap;
    *--sp = 0;
    *--sp = 0;

    for (uint32_t i = 0; i < 8; i++)
        *--sp = 0;

    thread->id = next_thread_id++;
    thread->stack_pointer = sp;
    thread->stack = stack;
    thread->entry = entry;
    thread->argument = argument;
    thread->address_space = 0;
    thread->state = THREAD_READY;

    thread->next = &bootstrap_thread;
    thread_tail->next = thread;
    thread_tail = thread;

    int id = (int)thread->id;
    restore_interrupt_flags(flags);
    return id;
}

int scheduler_create_user_thread(
    uint32_t entry,
    uint32_t user_stack,
    vmm_address_space_t *address_space)
{
    if (!scheduler_ready || !entry || !user_stack || !address_space ||
        !address_space->directory)
        return -1;

    uint32_t flags;
    __asm__ volatile("pushfl; popl %0; cli"
                     : "=r"(flags) :: "memory");

    if (scheduler_running && current_thread != &bootstrap_thread) {
        restore_interrupt_flags(flags);
        return -1;
    }

    thread_t *thread = kmalloc(sizeof(thread_t));
    if (!thread) {
        restore_interrupt_flags(flags);
        return -1;
    }

    void *stack = kmalloc(THREAD_STACK_SIZE);
    if (!stack) {
        kfree(thread);
        restore_interrupt_flags(flags);
        return -1;
    }

    uintptr_t top =
        ((uintptr_t)stack + THREAD_STACK_SIZE) & ~(uintptr_t)0xF;

    uint32_t *sp = (uint32_t *)top;

    /* User-mode IRET frame: SS, ESP, EFLAGS, CS, EIP. */
    *--sp = 0x23;
    *--sp = user_stack;
    *--sp = 0x202;
    *--sp = 0x1B;
    *--sp = entry;

    /* IRQ stub's vector and error-code slots. */
    *--sp = 0;
    *--sp = 0;

    /* PUSHA register frame. */
    for (uint32_t i = 0; i < 8; i++)
        *--sp = 0;

    thread->id = next_thread_id++;
    thread->stack_pointer = sp;
    thread->stack = stack;
    thread->entry = 0;
    thread->argument = 0;
    thread->address_space = address_space;
    thread->state = THREAD_READY;

    thread->next = &bootstrap_thread;
    thread_tail->next = thread;
    thread_tail = thread;

    int id = (int)thread->id;
    restore_interrupt_flags(flags);
    return id;
}

static thread_t *find_next_thread(void)
{
    thread_t *candidate = current_thread->next;

    while (candidate != current_thread) {
        if (candidate->state == THREAD_READY)
            return candidate;

        candidate = candidate->next;
    }

    if (current_thread->state == THREAD_READY)
        return current_thread;

    return 0;
}

uint32_t *scheduler_irq_tick(uint32_t *saved_stack)
{
    if (!scheduler_ready || !scheduler_running || !current_thread)
        return saved_stack;

    current_thread->stack_pointer = saved_stack;

    if (current_thread->state == THREAD_RUNNING)
        current_thread->state = THREAD_READY;

    thread_t *next = find_next_thread();

    if (!next) {
        if (current_thread->state != THREAD_BLOCKED &&
            current_thread->state != THREAD_DEAD)
            current_thread->state = THREAD_RUNNING;

        return saved_stack;
    }

    next->state = THREAD_RUNNING;
    current_thread = next;

    vmm_address_space_t *target_space =
        next->address_space ? next->address_space : kernel_address_space;

    if (target_space && vmm_address_space_current() != target_space) {
        if (vmm_address_space_switch(target_space) != 0)
            kernel_panic("Address-space switch failed!");
    }

    gdt_set_kernel_stack(scheduler_get_kernel_stack_top());

    return next->stack_pointer;
}

void scheduler_start(void)
{
    if (!scheduler_ready)
        return;

    scheduler_running = 1;
    __asm__ volatile("sti" ::: "memory");
}

void scheduler_yield(void)
{
    if (scheduler_running)
        __asm__ volatile("sti; hlt" ::: "memory");
}

void scheduler_block_current(void)
{
    if (!scheduler_running || !current_thread ||
        current_thread == &bootstrap_thread)
        kernel_panic("Invalid thread block!");

    uint32_t flags;
    __asm__ volatile("pushfl; popl %0; cli"
                     : "=r"(flags) :: "memory");

    thread_t *blocked = current_thread;
    blocked->state = THREAD_BLOCKED;

    while (blocked->state == THREAD_BLOCKED)
        __asm__ volatile("sti; hlt; cli" ::: "memory");

    restore_interrupt_flags(flags);
}

void scheduler_unblock(uint32_t thread_id)
{
    uint32_t flags;
    __asm__ volatile("pushfl; popl %0; cli"
                     : "=r"(flags) :: "memory");

    thread_t *thread = bootstrap_thread.next;

    while (thread != &bootstrap_thread) {
        if (thread->id == thread_id) {
            if (thread->state == THREAD_BLOCKED)
                thread->state = THREAD_READY;
            break;
        }

        thread = thread->next;
    }

    restore_interrupt_flags(flags);
}

void scheduler_exit(void)
{
    if (!scheduler_running || !current_thread ||
        current_thread == &bootstrap_thread)
        kernel_panic("Invalid thread exit!");

    current_thread->state = THREAD_DEAD;

    for (;;)
        __asm__ volatile("sti; hlt; cli" ::: "memory");
}

void scheduler_reap(void)
{
    if (!scheduler_ready || !scheduler_running ||
        current_thread != &bootstrap_thread)
        return;

    uint32_t flags;
    __asm__ volatile("pushfl; popl %0; cli"
                     : "=r"(flags) :: "memory");

    thread_t *previous = &bootstrap_thread;
    thread_t *thread = bootstrap_thread.next;

    while (thread != &bootstrap_thread) {
        thread_t *next = thread->next;

        if (thread->state == THREAD_DEAD) {
            previous->next = next;

            if (thread_tail == thread)
                thread_tail = previous;

            kfree(thread->stack);
            kfree(thread);
        } else {
            previous = thread;
        }

        thread = next;
    }

    restore_interrupt_flags(flags);
}

uint32_t scheduler_get_current_id(void)
{
    return current_thread ? current_thread->id : 0;
}

uint32_t scheduler_get_kernel_stack_top(void)
{
    if (!current_thread || current_thread == &bootstrap_thread)
        return (uint32_t)(uintptr_t)&stack_top;

    uintptr_t top = (uintptr_t)current_thread->stack + THREAD_STACK_SIZE;
    return (uint32_t)(top & ~(uintptr_t)0xF);
}
