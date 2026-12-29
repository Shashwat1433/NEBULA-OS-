#ifndef NEBULA_SCHEDULER_H
#define NEBULA_SCHEDULER_H

#include <stdint.h>

void scheduler_initialize(void);
int scheduler_create_thread(void (*entry)(void *), void *argument);
void scheduler_start(void);
void scheduler_yield(void);
void scheduler_block_current(void);
void scheduler_unblock(uint32_t thread_id);
void scheduler_exit(void);
void scheduler_reap(void);
uint32_t scheduler_get_current_id(void);
uint32_t *scheduler_irq_tick(uint32_t *saved_stack);
uint32_t scheduler_get_kernel_stack_top(void);

#endif
