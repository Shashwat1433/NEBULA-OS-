#include "../include/idt.h"
#include "../include/isr.h"

static struct idt_entry idt[IDT_ENTRIES];
static struct idt_ptr idtr;

static void idt_set_gate(
    uint8_t vector,
    uint32_t handler,
    uint16_t selector,
    uint8_t type_attr
)
{
    idt[vector].offset_low = handler & 0xFFFF;
    idt[vector].selector = selector;
    idt[vector].zero = 0;
    idt[vector].type_attr = type_attr;
    idt[vector].offset_high = (handler >> 16) & 0xFFFF;
}

void idt_init(void)
{
    for (int i = 0; i < IDT_ENTRIES; i++)
    {
        idt_set_gate((uint8_t)i, 0, 0, 0);
    }

    void (*isr_handlers[32])(void) = {
        isr0, isr1, isr2, isr3,
        isr4, isr5, isr6, isr7,
        isr8, isr9, isr10, isr11,
        isr12, isr13, isr14, isr15,
        isr16, isr17, isr18, isr19,
        isr20, isr21, isr22, isr23,
        isr24, isr25, isr26, isr27,
        isr28, isr29, isr30, isr31
    };

    for (int i = 0; i < 32; i++)
    {
        idt_set_gate(
            (uint8_t)i,
            (uint32_t)isr_handlers[i],
            0x08,
            0x8E
        );
    }

    idtr.limit = sizeof(idt) - 1;
    idtr.base = (uint32_t)idt;

    __asm__ volatile ("lidt %0" : : "m"(idtr));
}
