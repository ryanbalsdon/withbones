#ifndef EDITOR_FRAME_H
#define EDITOR_FRAME_H

// The sprite's frame, which is the area that is meant to be seen. Dragging its edges resizes it.
//
// Places in a sprite are measured from the frame's upper left corner. So when its left or top edge moves,
// every layer without a parent is moved as far from it as before, and the sprite stays where it is on
// the screen.

#include "project.h"
#include "ui.h"

bool frame_exists(void);
// In the sprite's own units. Empty if there is none.
wb_rect_t frame_bounds(void);

// Moves its edges outward by whole pixels, or inward if they are below 0. It always stays at least a pixel
// wide and high.
void frame_grow(float left, float top, float right, float bottom);
// Puts one around the layout, so that all of it is inside.
void frame_add(void);
// The layers stay where they are.
void frame_remove(void);

// Does what the mouse asks. Returns true if it is using the mouse, so nothing else should. It leaves the
// mouse alone where something in front of it wants it.
bool frame_run(touch_t touch, bool is_in_front);
// Fills the area, and draws the frame in it.
void frame_draw(wb_rect_t area);

#endif
