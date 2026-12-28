#ifndef INFO_H
#define INFO_H

#include <withbones/sprite.h>

// Prints what is in a sprite: its animations, then its layers, each indented under its parent.
void info_print(wb_sprite_t* sprite, const char* path);

#endif
