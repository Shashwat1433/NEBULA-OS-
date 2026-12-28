#include "include/mutex.h"
#include "include/scheduler.h"
#include "include/panic.h"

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

    uint32_t current = scheduler_get_current_id() + 1U;

    for (;;)
    {
        uint32_t flags;
        __asm__ volatile("pushfl; popl %0; cli"
                         : "=r"(flags) :: "memory");

        if (!mutex->locked)
        {
            mutex->locked = 1;
            mutex->owner = current;

            __asm__ volatile("pushl %0; popfl"
                             :: "r"(flags) : "memory");
            return;
        }

        if (mutex->owner == current)
            kernel_panic("Recursive mutex lock detected!");

        if (scheduler_get_current_id() == 0)
        {
            __asm__ volatile("pushl %0; popfl"
                             :: "r"(flags) : "memory");
            scheduler_yield();
            continue;
        }

        if (mutex->wait_count >= MUTEX_MAX_WAITERS)
            kernel_panic("Mutex wait queue full!");

        mutex->waiters[mutex->wait_count++] = scheduler_get_current_id();

        scheduler_block_current();

        __asm__ volatile("pushl %0; popfl"
                         :: "r"(flags) : "memory");
    }
}

void mutex_unlock(mutex_t *mutex)
{
    if (!mutex)
        return;

    uint32_t current = scheduler_get_current_id() + 1U;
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
