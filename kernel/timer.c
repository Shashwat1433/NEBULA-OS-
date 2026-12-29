#include "include/timer.h"
#include "include/irq.h"

#define PIT_COMMAND 0x43
#define PIT_CHANNEL0 0x40
#define PIT_BASE_FREQUENCY 1193182

static volatile uint32_t timer_ticks = 0;

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static void timer_irq_handler(void)
{
    timer_ticks++;
}

void timer_initialize(uint32_t frequency)
{
    if (frequency == 0)
        return;

    uint32_t divisor = PIT_BASE_FREQUENCY / frequency;

    if (divisor < 1)
        divisor = 1;
    if (divisor > 65535)
        divisor = 65535;

    irq_install_handler(0, timer_irq_handler);

    outb(PIT_COMMAND, 0x36);
    outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CHANNEL0, (uint8_t)((divisor >> 8) & 0xFF));

    irq_enable(0);
}

uint32_t timer_get_ticks(void)
{
    return timer_ticks;
}
