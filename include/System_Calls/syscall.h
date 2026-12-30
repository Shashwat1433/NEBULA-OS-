#ifndef NEBULA_SYSCALL_H
#define NEBULA_SYSCALL_H

#include <stdint.h>

#define SYS_WRITE 1
#define SYS_EXIT  2

struct syscall_registers {
    uint32_t edi, esi, ebp, esp;
    uint32_t ebx, edx, ecx, eax;
};

void syscall_initialize(void);
uint32_t syscall_dispatch(struct syscall_registers *registers);

#endif
