#include "include/mutex.h"
#include "include/scheduler.h"

void mutex_initialize(mutex_t *mutex)
{
    if (mutex)
        __atomic_store_n(&mutex->locked, 0, __ATOMIC_RELAXED);
}

void mutex_lock(mutex_t *mutex)
{
    if (!mutex)
        return;

    for (;;)
    {
        uint32_t expected = 0;
        if (__atomic_compare_exchange_n(&mutex->locked, &expected, 1, 0,
                                        __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
            return;

        scheduler_yield();
    }
}

void mutex_unlock(mutex_t *mutex)
{
    if (mutex)
        __atomic_store_n(&mutex->locked, 0, __ATOMIC_RELEASE);
}
