// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_ANIMATION_H
#define WB_ANIMATION_H

// The parts of an animation that only the library uses. The rest is in
// withbones/sprite.h.

#include "layer.h"
#include "storage.h"

// Only animation.c uses what is inside. It is here so that a list can hold whole animations.
typedef struct {
  char name[WB_NAME_SIZE];
  int layer;    // the one it moves, as a place in the sprite's list
  float length; // in seconds
  bool do_loop;

  bool selected;
  float start_offset; // in seconds, added to the time it is sampled at

  // Its run in the sprite's list of keyframes. They are of every kind, in the order added.
  int first_keyframe, keyframe_count;
} wb_animation_t;

// A sprite keeps the animations of all its layers in one list. Only the sprite adds to it.
WB_DEFINE_ARRAY(wb_animations, wb_animation_t)

// The keyframes of all the animations are in one list too, in the same order. Each animation
// knows which part of it is its own.
WB_DEFINE_ARRAY(wb_keyframes, wb_keyframe_t)

// Returns NULL if this layer has no animation with this name.
wb_animation_t* wb_animations_find(const wb_animations_t* animations, const char* name, int layer);

// The layer is a place in the sprite's list of layers. The first keyframe is the place in
// its list where this animation's will go.
wb_animation_t wb_animation_make(int layer, int first_keyframe);

// Moves its layer to where it is at this time. Does nothing unless it is selected.
void wb_animation_move_layer(const wb_animation_t* self, const wb_keyframes_t* keyframes,
                             const wb_layers_t* layers, float time);
// Fills in how the bone has moved at this time, with one entry for each kind of
// movement. They are laid out as wb_matrix_transform takes them.
void wb_animation_sample(const wb_animation_t* self, const wb_keyframes_t* keyframes, float time,
                         wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT]);

// Selecting an animation that is already selected keeps its original offset.
void wb_animation_select(wb_animation_t* self, float start_offset);
void wb_animation_deselect(wb_animation_t* self);

// The places in the list of the animation's first keyframe, and just after its last.
int wb_animation_first_keyframe(const wb_animation_t* self);
int wb_animation_keyframes_end(const wb_animation_t* self);
// Call these when a keyframe has been put just after its last, for the animation it belongs to and
// for each one whose keyframes come later.
void wb_animation_grow_keyframes(wb_animation_t* self);
void wb_animation_shift_keyframes(wb_animation_t* self, int places);
// The same for one that has been removed.
void wb_animation_shrink_keyframes(wb_animation_t* self);

bool wb_animation_is_named(const wb_animation_t* self, const char* name);
// Returns false and keeps the old name if the new one is missing or too long.
bool wb_animation_set_name(wb_animation_t* self, const char* name);
const char* wb_animation_get_name(const wb_animation_t* self);
int wb_animation_get_layer(const wb_animation_t* self);
void wb_animation_set_layer(wb_animation_t* self, int layer);
void wb_animation_set_length(wb_animation_t* self, float length);
float wb_animation_get_length(const wb_animation_t* self);
void wb_animation_set_looping(wb_animation_t* self, bool do_loop);
bool wb_animation_is_looping(const wb_animation_t* self);

#endif
