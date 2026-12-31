#ifndef LOAD_H
#define LOAD_H

#include <withbones/sprite.h>

// Reads a sprite and checks that it can be shown. These print what is wrong. They do not need OpenGL.

// Returns NULL if the file cannot be read or has a problem. Free the sprite afterwards.
wb_sprite_t* load_sprite(const char* path);

// Writes the path of the image that the sprite names. The other path is the sprite's own file. Returns false
// if it names none, or there is no room for it.
bool load_find_image(char* found, size_t size, const wb_sprite_t* sprite, const char* path);

// Returns false if the sprite does not have the animation, and prints the ones it has.
bool load_has_animation(const wb_sprite_t* sprite, const char* name);

// Finds the sprite's frame, at the scale in its file. Without one it finds the rectangle around every layer
// that is not hidden, where the layout puts it. That includes the ones that are invisible until an animation
// shows them. Returns false if there is nothing to see. It stops every animation.
bool load_find_bounds(wb_sprite_t* sprite, wb_rect_t* bounds);

#endif
