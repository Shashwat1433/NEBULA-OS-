#ifndef NEBULA_MUTEX_H
#define NEBULA_MUTEX_H

#include <stdint.h>

typedef struct
{
    volatile uint32_t locked;
    volatile uint32_t owner;
} mutex_t;

void mutex_initialize(mutex_t *mutex);
void mutex_lock(mutex_t *mutex);
void mutex_unlock(mutex_t *mutex);

#endif
