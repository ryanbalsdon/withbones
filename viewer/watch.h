#ifndef WATCH_H
#define WATCH_H

#include "file.h"
#include <GLFW/glfw3.h>
#include <withbones/sprite.h>

// Loads a sprite and its image again whenever their files change. It does that on a thread of its own, so
// that whatever is on the screen never has to wait.
//
// A file that cannot be loaded changes nothing. The thread prints what is wrong, and tries again after the
// next change.

// What to show from now on. Each is NULL if it is still the same. Both now belong to the caller.
typedef struct {
  wb_sprite_t* sprite;
  wb_texture_t* texture;
} changes_t;

// The files are the ones on the screen now. The context has to share its textures with the one that draws,
// and belongs to the thread until watch_stop. Returns false if the thread cannot start.
bool watch_start(files_t files, GLFWwindow* context);

// Everything that has finished loading since the last call. It never waits for a file. A sprite that names
// another image always comes together with it.
changes_t watch_take(void);

// Does nothing if it is not running. Call this before OpenGL ends.
void watch_stop(void);

#endif
