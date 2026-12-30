// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_SPRITE_PRIVATE_H
#define WB_SPRITE_PRIVATE_H

// The parts of a sprite that only the library uses. The rest is in
// withbones/sprite.h and withbones/edit.h.

#include <withbones/sprite.h>
#include "animation.h"
#include "layer.h"

// A layer's turn to be drawn.
typedef struct {
  float z; // always a whole number
  int layer;
} wb_turn_t;
WB_DEFINE_ARRAY(wb_turns, wb_turn_t)

// Only sprite.c uses what is inside. It is here so that json.c can load into one on the stack.
struct wb_sprite {
  wb_layers_t layers;                  // of every tree, with parents before their children
  wb_animations_t animations;          // of every layer
  wb_keyframes_t keyframes;            // of every animation, in the same order
  wb_turns_t turns;                    // of every layer, from back to front. Each draw sorts them
  char image_file[WB_IMAGE_FILE_SIZE]; // or empty. Nothing here reads it
  wb_size_t image_size;                // in pixels. Only files use it
  float scale;                         // the size of the whole picture
  float time;                          // in seconds

  // What the last draw made. Callers only borrow it. The sprite keeps it so that the
  // next draw can use the same memory, and so that wb_sprite_free can free it.
  wb_mesh_t* mesh;

  char load_error[256]; // why the last load failed, or empty if it worked
};

// ---- Look inside ----

const wb_layers_t* wb_sprite_get_layers(const wb_sprite_t* self);
const wb_animations_t* wb_sprite_get_animations(const wb_sprite_t* self);
const wb_keyframes_t* wb_sprite_get_keyframes(const wb_sprite_t* self);

// ---- Build ----
//
// The public functions find layers and animations by name. These skip the search. The
// pointers only last until another layer or animation is added, because that can move them.

typedef struct {
  int layers, animations, keyframes;
} wb_sprite_counts_t;

// Makes room for this many of each, so that the lists don't have to grow while they fill.
// Returns false if memory runs out.
bool wb_sprite_reserve(wb_sprite_t* self, wb_sprite_counts_t counts);

// The parent is a place in the list of layers, or WB_NO_LAYER. Returns NULL if the name is
// missing, too long or already taken, or if memory runs out.
wb_layer_t* wb_sprite_new_layer(wb_sprite_t* self, const char* name, int parent);
// The same, for an animation of the layer at this place. Only that layer's names are taken.
wb_animation_t* wb_sprite_new_animation(wb_sprite_t* self, const char* name, int layer);
// Returns false if memory runs out.
bool wb_sprite_new_keyframe(wb_sprite_t* self, wb_animation_t* animation, wb_keyframe_t keyframe);

// Swaps everything the two sprites hold, except what they last drew.
void wb_sprite_swap(wb_sprite_t* self, wb_sprite_t* other);
// Frees the layers, animations and keyframes, but not the mesh or the sprite.
void wb_sprite_free_contents(wb_sprite_t* self);

#endif
