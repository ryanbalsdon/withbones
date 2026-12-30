#ifndef STAGE_H
#define STAGE_H

#include <withbones/sprite.h>

// Draws a sprite, in a window or into a file. These print what is wrong and return false if
// they fail.

// One or more moments of an animation, and how much room they get.
typedef struct {
  const char* animation; // NULL to play nothing, which shows the sprite's layout
  const float* times;    // in seconds
  int count;             // at least 1
  float margin;          // the room on each side of the layout, in sizes of the layout
  int size;              // how many pixels wide and high to save a picture. A window has its own size
} poses_t;

// Saves a picture of each pose, at one scale. If there are several, their files are numbered by
// file_number. Opens no window, and does not need a screen on Linux.
bool stage_save_pictures(wb_sprite_t* sprite, const char* image, poses_t poses, const char* save);

// Stays at the first pose if it is paused, and otherwise plays the animation. One that loops
// repeats, and one that plays once stops at its end for a second before it is played again.
// Returns when the window is closed.
bool stage_show_window(wb_sprite_t* sprite, const char* path, const char* image, poses_t poses,
                       bool is_paused);

#endif
