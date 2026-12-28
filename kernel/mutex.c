#include "include/mutex.h"
#include "include/scheduler.h"
#include "include/panic.h"

void mutex_initialize(mutex_t *mutex)
{
    if (mutex)
    {
        __atomic_store_n(&mutex->owner, 0, __ATOMIC_RELAXED);
        __atomic_store_n(&mutex->locked, 0, __ATOMIC_RELAXED);
    }
}

void mutex_lock(mutex_t *mutex)
{
    if (!mutex)
        return;

    uint32_t current = scheduler_get_current_id() + 1U;

    for (;;)
    {
        uint32_t expected = 0;

        if (__atomic_compare_exchange_n(&mutex->locked, &expected, 1, 0,
                                        __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
        {
            __atomic_store_n(&mutex->owner, current, __ATOMIC_RELAXED);
            return;
        }

        if (__atomic_load_n(&mutex->owner, __ATOMIC_RELAXED) == current)
            kernel_panic("Recursive mutex lock detected!");

        scheduler_yield();
    }
}

void mutex_unlock(mutex_t *mutex)
{
    if (!mutex)
        return;

    uint32_t current = scheduler_get_current_id() + 1U;

    if (!__atomic_load_n(&mutex->locked, __ATOMIC_RELAXED) ||
        __atomic_load_n(&mutex->owner, __ATOMIC_RELAXED) != current)
        kernel_panic("Invalid mutex unlock!");

    __atomic_store_n(&mutex->owner, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&mutex->locked, 0, __ATOMIC_RELEASE);
}
