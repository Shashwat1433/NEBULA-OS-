#ifndef NEBULA_HEAP_H
#define NEBULA_HEAP_H

#include <stdint.h>

int heap_initialize(void);
void *kmalloc(uint32_t size);
void kfree(void *pointer);

#endif
