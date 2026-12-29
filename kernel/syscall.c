#include <stdint.h>
#include "include/syscall.h"
#include "include/vmm.h"
#include "include/terminal.h"
#include "include/process.h"

#define SYSCALL_MAX_WRITE 4096U

uint32_t syscall_dispatch(struct syscall_registers *registers)
{
    if (!registers)
        return (uint32_t)-1;

    switch (registers->eax) {
        case SYS_WRITE: {
            uint32_t address = registers->ebx;
            uint32_t length = registers->ecx;

            if (length > SYSCALL_MAX_WRITE)
                return (uint32_t)-1;

            if (!vmm_user_range_valid(address, length))
                return (uint32_t)-1;

            const char *buffer = (const char *)(uintptr_t)address;

            for (uint32_t i = 0; i < length; i++)
                terminal_putchar(buffer[i]);

            return length;
        }

        case SYS_EXIT:
            if (process_get_current_pid() == 0)
                return (uint32_t)-1;

            process_exit_current((int)registers->ebx);
            return (uint32_t)-1;

        default:
            return (uint32_t)-1;
    }
}

void syscall_initialize(void)
{
}
