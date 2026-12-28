#ifndef NEBULA_KEYBOARD_H
#define NEBULA_KEYBOARD_H

#define KEY_UP       256
#define KEY_DOWN     257
#define KEY_LEFT     258
#define KEY_RIGHT    259

void keyboard_initialize(void);
char keyboard_getchar(void);
int keyboard_getkey(void);

#endif
