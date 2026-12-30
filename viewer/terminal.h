#ifndef TERMINAL_H
#define TERMINAL_H

#include <stdbool.h>

// Shows a picture in the terminal, for programs that run on another computer. It is sent as text, so it
// goes wherever the terminal's text does. The terminal has to know kitty's graphics protocol.

// Returns false if there is no terminal, or it cannot show pictures. Then there is nothing to close.
bool terminal_open(void);

// Shows a picture as large as fits, in place of the last one. Its size is in pixels, and they are in
// RGBA with the bottom row first, as OpenGL gives them. All of them have to be the same size, and opaque.
// Returns false if the terminal refuses it.
bool terminal_show(const unsigned char* pixels, int width, int height);

// Waits until it is time for the next picture. That is later after a large one, so that they do not pile up
// on their way to the screen.
void terminal_wait(void);

// Whether a key has been pressed since terminal_open. Only terminal_show notices them.
bool terminal_has_key(void);

// Leaves the last picture where it is.
void terminal_close(void);

#endif
