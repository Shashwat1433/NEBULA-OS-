#include <stdint.h>
#include "include/mutex.h"
#include "include/scheduler.h"
#include "include/panic.h"

typedef struct
{
    uint32_t thread_id;
    uint32_t waiting_for;
} wait_edge_t;

static wait_edge_t wait_graph[MUTEX_MAX_TRACKED];

static int find_edge(uint32_t id)
{
    for (uint32_t i = 0; i < MUTEX_MAX_TRACKED; i++)
        if (wait_graph[i].thread_id == id)
            return (int)i;

    return -1;
}

static void remove_edge(uint32_t id)
{
    int i = find_edge(id);

    if (i >= 0)
    {
        wait_graph[i].thread_id = 0;
        wait_graph[i].waiting_for = 0;
    }
}

static void add_edge(uint32_t thread, uint32_t owner)
{
    int i = find_edge(thread);

    if (i < 0)
    {
        for (uint32_t j = 0; j < MUTEX_MAX_TRACKED; j++)
        {
            if (wait_graph[j].thread_id == 0)
            {
                i = (int)j;
                break;
            }
        }
    }

    if (i < 0)
        kernel_panic("Deadlock graph full!");

    wait_graph[i].thread_id = thread;
    wait_graph[i].waiting_for = owner;
}

int mutex_detect_deadlock(uint32_t thread_id)
{
    uint32_t current = thread_id;

    for (uint32_t depth = 0; depth < MUTEX_MAX_TRACKED; depth++)
    {
        int i = find_edge(current);

        if (i < 0)
            return 0;

        current = wait_graph[i].waiting_for;

        if (current == thread_id)
            return 1;

        if (current == 0)
            return 0;
    }

    return 1;
}

void mutex_initialize(mutex_t *mutex)
{
    if (!mutex)
        return;

    mutex->locked = 0;
    mutex->owner = 0;
    mutex->wait_count = 0;

    for (uint32_t i = 0; i < MUTEX_MAX_WAITERS; i++)
        mutex->waiters[i] = 0;
}

void mutex_lock(mutex_t *mutex)
{
    if (!mutex)
        return;

    uint32_t id = scheduler_get_current_id();
    uint32_t current = id + 1U;

    for (;;)
    {
        uint32_t flags;
        __asm__ volatile("pushfl; popl %0; cli"
                         : "=r"(flags) :: "memory");

        if (!mutex->locked)
        {
            mutex->locked = 1;
            mutex->owner = current;
            remove_edge(id);

            __asm__ volatile("pushl %0; popfl"
                             :: "r"(flags) : "memory");
            return;
        }

        if (mutex->owner == current)
            kernel_panic("Recursive mutex lock detected!");

        if (id == 0)
        {
            __asm__ volatile("pushl %0; popfl"
                             :: "r"(flags) : "memory");
            scheduler_yield();
            continue;
        }

        uint32_t owner_id = mutex->owner - 1U;
        add_edge(id, owner_id);

        if (mutex_detect_deadlock(id))
            kernel_panic("Deadlock detected!");

        if (mutex->wait_count >= MUTEX_MAX_WAITERS)
            kernel_panic("Mutex wait queue full!");

        int already_waiting = 0;

        for (uint32_t i = 0; i < mutex->wait_count; i++)
            if (mutex->waiters[i] == id)
                already_waiting = 1;

        if (!already_waiting)
            mutex->waiters[mutex->wait_count++] = id;

        scheduler_block_current();

        __asm__ volatile("pushl %0; popfl"
                         :: "r"(flags) : "memory");
    }
}

void mutex_unlock(mutex_t *mutex)
{
    if (!mutex)
        return;

    uint32_t id = scheduler_get_current_id();
    uint32_t current = id + 1U;
    uint32_t flags;

    __asm__ volatile("pushfl; popl %0; cli"
                     : "=r"(flags) :: "memory");

    if (!mutex->locked || mutex->owner != current)
        kernel_panic("Invalid mutex unlock!");

    mutex->owner = 0;
    mutex->locked = 0;

    uint32_t count = mutex->wait_count;
    mutex->wait_count = 0;

    for (uint32_t i = 0; i < count; i++)
    {
        scheduler_unblock(mutex->waiters[i]);
        mutex->waiters[i] = 0;
    }

    __asm__ volatile("pushl %0; popfl"
                     :: "r"(flags) : "memory");
}
