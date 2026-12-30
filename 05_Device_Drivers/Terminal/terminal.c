#include <stddef.h>
#include <stdint.h>
#include "terminal.h"

#define VGA_WIDTH 80
#define VGA_HEIGHT 25

#define COM1 0x3F8

static size_t terminal_row;
static size_t terminal_column;
static uint8_t terminal_color = 0x0F;
static int serial_enabled;

static volatile uint16_t *const VGA_MEMORY =
    (volatile uint16_t *)0xB8000;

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

static void serial_initialize(void)
{
    serial_enabled = 0;

    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x01);
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);

    /* Check whether the UART responds. */
    outb(COM1 + 7, 0x5A);

    if (inb(COM1 + 7) == 0x5A)
        serial_enabled = 1;
}

static void serial_putchar(char c)
{
    if (!serial_enabled)
        return;

    for (uint32_t i = 0; i < 10000; i++)
    {
        if (inb(COM1 + 5) & 0x20)
        {
            outb(COM1, (uint8_t)c);
            return;
        }
    }
}

static uint16_t make_entry(char c)
{
    return (uint16_t)c | ((uint16_t)terminal_color << 8);
}

void terminal_set_color(uint8_t color)
{
    terminal_color = color;
}

void terminal_clear(void)
{
    terminal_row = 0;
    terminal_column = 0;

    for (size_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
        VGA_MEMORY[i] = make_entry(' ');
}

static void terminal_scroll(void)
{
    for (size_t y = 1; y < VGA_HEIGHT; y++)
    {
        for (size_t x = 0; x < VGA_WIDTH; x++)
        {
            VGA_MEMORY[(y - 1) * VGA_WIDTH + x] =
                VGA_MEMORY[y * VGA_WIDTH + x];
        }
    }

    for (size_t x = 0; x < VGA_WIDTH; x++)
        VGA_MEMORY[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = make_entry(' ');

    terminal_row = VGA_HEIGHT - 1;
}

void terminal_initialize(void)
{
    serial_initialize();
    terminal_clear();
}

void terminal_putchar(char c)
{
    if (c == '\n')
    {
        serial_putchar('\r');
        serial_putchar('\n');

        terminal_column = 0;
        terminal_row++;
    }
    else if (c == '\r')
    {
        serial_putchar('\r');
        terminal_column = 0;
    }
    else if (c == '\b')
    {
        if (terminal_column > 0)
        {
            terminal_column--;
        }
        else if (terminal_row > 0)
        {
            terminal_row--;
            terminal_column = VGA_WIDTH - 1;
        }
        else
        {
            return;
        }

        serial_putchar('\b');
        serial_putchar(' ');
        serial_putchar('\b');

        VGA_MEMORY[terminal_row * VGA_WIDTH + terminal_column] =
            make_entry(' ');
    }
    else
    {
        serial_putchar(c);

        VGA_MEMORY[terminal_row * VGA_WIDTH + terminal_column] =
            make_entry(c);

        terminal_column++;

        if (terminal_column >= VGA_WIDTH)
        {
            terminal_column = 0;
            terminal_row++;
        }
    }

    if (terminal_row >= VGA_HEIGHT)
        terminal_scroll();
}

void terminal_writestring(const char *data)
{
    for (size_t i = 0; data[i] != '\0'; i++)
        terminal_putchar(data[i]);
}
