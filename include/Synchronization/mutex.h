#ifndef NEBULA_MUTEX_H
#define NEBULA_MUTEX_H

#include <stdint.h>

#define MUTEX_MAX_WAITERS 16
#define MUTEX_MAX_TRACKED 16

typedef struct
{
    volatile uint32_t locked;
    volatile uint32_t owner;
    uint32_t waiters[MUTEX_MAX_WAITERS];
    uint32_t wait_count;
} mutex_t;

void mutex_initialize(mutex_t *mutex);
void mutex_lock(mutex_t *mutex);
void mutex_unlock(mutex_t *mutex);
int mutex_detect_deadlock(uint32_t thread_id);

#endif
