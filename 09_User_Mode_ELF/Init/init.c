#include <stdint.h>

#define SYS_WRITE 1
#define SYS_EXIT  2

static void sys_write(const char *buffer, uint32_t length)
{
    __asm__ volatile (
        "int $0x80"
        :
        : "a"(SYS_WRITE), "b"(buffer), "c"(length)
        : "memory", "cc"
    );
}

static void sys_exit(int code)
{
    __asm__ volatile (
        "int $0x80"
        :
        : "a"(SYS_EXIT), "b"(code)
        : "memory", "cc"
    );

    for (;;)
        __asm__ volatile ("hlt");
}

void _start(void)
{
    static const char message[] =
        "NEBULA OS: User-space init is running!\n";

    sys_write(message, sizeof(message) - 1);
    sys_exit(0);
}
