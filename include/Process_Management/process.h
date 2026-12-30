#ifndef NEBULA_PROCESS_H
#define NEBULA_PROCESS_H

#include <stdint.h>
#include "vmm.h"

void process_initialize(void);

int process_create(
    const char *name,
    void (*entry)(void *),
    void *argument
);

int process_create_user(
    const char *name,
    uint32_t entry,
    uint32_t user_stack,
    vmm_address_space_t *address_space
);

void process_exit_current(int exit_code);
uint32_t process_get_current_pid(void);
void process_list(void);
void process_reap(void);

#endif
