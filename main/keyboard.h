#ifndef LILYGO_KEYBOARD_H
#define LILYGO_KEYBOARD_H
#include <stdbool.h>
#include <stdint.h>

enum { KB_PREV=1, KB_NEXT=2, KB_SETTINGS=4, KB_LIVE=8 };

typedef struct {
    bool enter;       /* Current Enter state, fed to the button state machine. */
    unsigned events;  /* KB_* events seen since the caller last cleared them. */
} KeyboardState;

bool keyboard_init(void);
void keyboard_poll(KeyboardState *state, int64_t now);

#endif
