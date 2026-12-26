#ifndef NEBULA_PANIC_H
#define NEBULA_PANIC_H

__attribute__((noreturn))
void kernel_panic(const char *message);

#endif
