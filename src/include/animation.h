// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_ANIMATION_H
#define WB_ANIMATION_H

// The parts of an animation that only the library uses. The rest is in
// withbones/sprite.h.

#include "layer.h"
#include "storage.h"

// A sprite keeps the animations of all its layers in one list. Only the sprite adds to it.
WB_DEFINE_ARRAY(wb_animations, wb_animation_t*)

// Returns NULL if this layer has no animation with this name.
wb_animation_t* wb_animations_find(const wb_animations_t* animations, const char* name, int layer);

// The layer is a place in the sprite's list of layers.
wb_animation_t* wb_animation_alloc(int layer);
wb_animation_t* wb_animation_free(wb_animation_t* self);

// Moves its layer to where it is at this time. Does nothing unless it is selected.
void wb_animation_move_layer(wb_animation_t* self, const wb_layers_t* layers, float time);
// Fills in how the bone has moved at this time, with one entry for each kind of
// movement. They are laid out as wb_matrix_transform takes them.
void wb_animation_sample(wb_animation_t* self, float time, wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT]);

// Selecting an animation that is already selected keeps its original offset.
void wb_animation_select(wb_animation_t* self, float start_offset);
void wb_animation_deselect(wb_animation_t* self);

bool wb_animation_is_named(const wb_animation_t* self, const char* name);
// Returns false and keeps the old name if the new one is missing or too long.
bool wb_animation_set_name(wb_animation_t* self, const char* name);
const char* wb_animation_get_name(wb_animation_t* self);
int wb_animation_get_layer(const wb_animation_t* self);
void wb_animation_set_length(wb_animation_t* self, float length);
float wb_animation_get_length(wb_animation_t* self);

#endif
