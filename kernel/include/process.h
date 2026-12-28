#ifndef NEBULA_PROCESS_H
#define NEBULA_PROCESS_H

#include <stdint.h>

void process_initialize(void);
int process_create(const char *name, void (*entry)(void *), void *argument);
uint32_t process_get_current_pid(void);
void process_list(void);

#endif
