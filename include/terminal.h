#ifndef NEBULA_TERMINAL_H
#define NEBULA_TERMINAL_H

#include <stdint.h>

void terminal_initialize(void);
void terminal_clear(void);
void terminal_set_color(uint8_t color);
void terminal_putchar(char c);
void terminal_writestring(const char *data);

#endif
