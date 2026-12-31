#ifndef STAGE_H
#define STAGE_H

#include "file.h"
#include <withbones/sprite.h>

// Draws a sprite, in a window, in the terminal or into a file. These print what is wrong and return false if
// they fail.

// One or more moments of an animation, and how much room they get.
typedef struct {
  const char* animation; // NULL to play nothing, which shows the sprite's layout
  const float* times;    // in seconds
  int count;             // at least 1
  float margin;          // the room on each side of the frame, in sizes of the frame's longest side. A sprite
                         // without a frame has room around its layout instead
  bool is_margin_given;  // or it was chosen for this sprite, and has to be again for a changed one
  int size;              // how many pixels the longest side of a picture has. It is square without a frame. A
                         // window has its own size
} poses_t;

// The margin for when none is given. A frame already says how much room there should be, so it gets none.
float stage_choose_margin(const wb_sprite_t* sprite, bool is_saved);

// Saves a picture of each pose, at one scale. If there are several, their files are numbered by
// file_number. Says so if a pose does not fit in its picture. Opens no window, and does not need a screen on
// Linux.
bool stage_save_pictures(wb_sprite_t* sprite, const char* image, poses_t poses, const char* save);

// These two load the sprite again when its files change. They go on with the same animation at the same time,
// or show the layout for as long as the sprite does not have it. The old sprite is freed then, and the caller
// frees the one that is there in the end.

// Plays the animation in the terminal, which has to be open, until a key is pressed, and closes it. If it is
// paused, it shows the first pose and returns, so it never changes. Opens no window either.
bool stage_show_in_terminal(wb_sprite_t** sprite, files_t files, poses_t poses, bool is_paused);

// Stays at the first pose if it is paused, and otherwise plays the animation. One that loops
// repeats, and one that plays once stops at its end for a second before it is played again.
// Returns when the window is closed.
bool stage_show_window(wb_sprite_t** sprite, files_t files, poses_t poses, bool is_paused);

#endif
