#include <stddef.h>
#include <stdint.h>
#include "../include/terminal.h"

#define VGA_WIDTH 80
#define VGA_HEIGHT 25

static size_t terminal_row;
static size_t terminal_column;
static uint8_t terminal_color = 0x0F;

static volatile uint16_t *const VGA_MEMORY =
    (volatile uint16_t *)0xB8000;

static uint16_t make_entry(char c)
{
    return (uint16_t)c | ((uint16_t)terminal_color << 8);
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
    terminal_clear();
}

void terminal_putchar(char c)
{
    if (c == '\n')
    {
        terminal_column = 0;
        terminal_row++;
    }
    else if (c == '\r')
    {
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

        VGA_MEMORY[terminal_row * VGA_WIDTH + terminal_column] =
            make_entry(' ');
    }
    else
    {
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
