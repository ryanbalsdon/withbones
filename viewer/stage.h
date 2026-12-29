#ifndef STAGE_H
#define STAGE_H

#include <withbones/sprite.h>

// Draws a sprite, in a window or into a file. These print what is wrong and return false if
// they fail.

typedef struct {
  const char* animation; // NULL to play nothing, which shows the sprite's layout
  float time;            // in seconds
} pose_t;

// Opens no window, and does not need a screen on Linux.
bool stage_save_picture(wb_sprite_t* sprite, const char* image, pose_t pose, const char* save);

// Returns when the window is closed. Unless it is paused, an animation that loops repeats, and
// one that plays once stops at its end for a second before it is played again.
bool stage_show_window(wb_sprite_t* sprite, const char* path, const char* image, pose_t pose, bool is_paused);

#endif
