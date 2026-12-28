#include <stdint.h>
#include "../include/keyboard.h"
#include "../include/irq.h"

#define BUFFER_SIZE 128

static volatile int key_buffer[BUFFER_SIZE];
static volatile uint8_t head = 0;
static volatile uint8_t tail = 0;

static uint8_t left_shift = 0;
static uint8_t right_shift = 0;
static uint8_t extended_key = 0;

static const char normal_map[128] = {
    [0x02]='1',[0x03]='2',[0x04]='3',[0x05]='4',
    [0x06]='5',[0x07]='6',[0x08]='7',[0x09]='8',
    [0x0A]='9',[0x0B]='0',[0x0C]='-',[0x0D]='=',
    [0x0E]='\b',[0x0F]='\t',
    [0x10]='q',[0x11]='w',[0x12]='e',[0x13]='r',
    [0x14]='t',[0x15]='y',[0x16]='u',[0x17]='i',
    [0x18]='o',[0x19]='p',[0x1A]='[',[0x1B]=']',
    [0x1C]='\n',
    [0x1E]='a',[0x1F]='s',[0x20]='d',[0x21]='f',
    [0x22]='g',[0x23]='h',[0x24]='j',[0x25]='k',
    [0x26]='l',[0x27]=';',[0x28]='\'',[0x29]='`',
    [0x2B]='\\',
    [0x2C]='z',[0x2D]='x',[0x2E]='c',[0x2F]='v',
    [0x30]='b',[0x31]='n',[0x32]='m',
    [0x33]=',',[0x34]='.',[0x35]='/',[0x39]=' '
};

static const char shift_map[128] = {
    [0x02]='!',[0x03]='@',[0x04]='#',[0x05]='$',
    [0x06]='%',[0x07]='^',[0x08]='&',[0x09]='*',
    [0x0A]='(',[0x0B]=')',[0x0C]='_',[0x0D]='+',
    [0x10]='Q',[0x11]='W',[0x12]='E',[0x13]='R',
    [0x14]='T',[0x15]='Y',[0x16]='U',[0x17]='I',
    [0x18]='O',[0x19]='P',
    [0x1A]='{',[0x1B]='}',
    [0x1E]='A',[0x1F]='S',[0x20]='D',[0x21]='F',
    [0x22]='G',[0x23]='H',[0x24]='J',[0x25]='K',
    [0x26]='L',[0x27]=':',[0x28]='"',[0x29]='~',
    [0x2B]='|',
    [0x2C]='Z',[0x2D]='X',[0x2E]='C',[0x2F]='V',
    [0x30]='B',[0x31]='N',[0x32]='M',
    [0x33]='<',[0x34]='>',[0x35]='?',[0x39]=' '
};

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;

    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));

    return value;
}

static void push_key(int key)
{
    uint8_t next = (head + 1) & (BUFFER_SIZE - 1);

    if (next != tail)
    {
        key_buffer[head] = key;
        head = next;
    }
}

static void keyboard_irq_handler(void)
{
    uint8_t scancode = inb(0x60);

    if (scancode == 0xE0)
    {
        extended_key = 1;
        return;
    }

    if (extended_key)
    {
        extended_key = 0;

        switch (scancode)
        {
            case 0x48: push_key(KEY_UP); return;
            case 0x50: push_key(KEY_DOWN); return;
            case 0x4B: push_key(KEY_LEFT); return;
            case 0x4D: push_key(KEY_RIGHT); return;
            default: return;
        }
    }

    if (scancode == 0x2A)
    {
        left_shift = 1;
        return;
    }

    if (scancode == 0x36)
    {
        right_shift = 1;
        return;
    }

    if (scancode == 0xAA)
    {
        left_shift = 0;
        return;
    }

    if (scancode == 0xB6)
    {
        right_shift = 0;
        return;
    }

    if (scancode & 0x80)
        return;

    uint8_t shift = left_shift || right_shift;

    char c = shift && shift_map[scancode]
        ? shift_map[scancode]
        : normal_map[scancode];

    if (c != '\0')
        push_key((int)c);
}

void keyboard_initialize(void)
{
    head = 0;
    tail = 0;

    left_shift = 0;
    right_shift = 0;
    extended_key = 0;

    irq_install_handler(1, keyboard_irq_handler);
    irq_enable(1);

    __asm__ volatile ("sti");
}

int keyboard_getkey(void)
{
    for (;;)
    {
        __asm__ volatile ("cli");

        if (head != tail)
        {
            int key = key_buffer[tail];

            tail = (tail + 1) & (BUFFER_SIZE - 1);

            __asm__ volatile ("sti");

            return key;
        }

        __asm__ volatile ("sti; hlt");
    }
}

char keyboard_getchar(void)
{
    return (char)keyboard_getkey();
}
