#include "../include/irq.h"
#include "../include/terminal.h"

#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1
#define PIC_EOI      0x20

static void (*irq_handlers[16])(void);

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

void irq_install_handler(uint8_t irq, void (*handler)(void))
{
    if (irq < 16)
        irq_handlers[irq] = handler;
}

void irq_enable(uint8_t irq)
{
    if (irq < 8)
    {
        uint8_t mask = inb(PIC1_DATA);
        outb(PIC1_DATA, mask & ~(1 << irq));
    }
    else if (irq < 16)
    {
        uint8_t mask = inb(PIC2_DATA);
        outb(PIC2_DATA, mask & ~(1 << (irq - 8)));

        uint8_t master_mask = inb(PIC1_DATA);
        outb(PIC1_DATA, master_mask & ~(1 << 2));
    }
}

void irq_handler(uint32_t irq)
{
    if (irq >= 16)
        return;

    if (irq_handlers[irq])
        irq_handlers[irq]();

    if (irq >= 8)
        outb(PIC2_COMMAND, PIC_EOI);

    outb(PIC1_COMMAND, PIC_EOI);
}

void irq_init(void)
{
    uint8_t master_mask = inb(PIC1_DATA);
    uint8_t slave_mask = inb(PIC2_DATA);

    outb(PIC1_COMMAND, 0x11);
    outb(PIC2_COMMAND, 0x11);

    outb(PIC1_DATA, 0x20);
    outb(PIC2_DATA, 0x28);

    outb(PIC1_DATA, 0x04);
    outb(PIC2_DATA, 0x02);

    outb(PIC1_DATA, 0x01);
    outb(PIC2_DATA, 0x01);

    outb(PIC1_DATA, master_mask);
    outb(PIC2_DATA, slave_mask);

    terminal_writestring("PIC remapped: IRQ 0-15 -> IDT 32-47.\n");
}
