#ifndef INFO_H
#define INFO_H

#include <withbones/sprite.h>

// Prints what is in a sprite: its animations, then its layers, each indented under its parent, and then the
// order they are drawn in. That is at a time in seconds in an animation, or in the layout if it is NULL.
void info_print(wb_sprite_t* sprite, const char* path, const char* animation, float time);

#endif
