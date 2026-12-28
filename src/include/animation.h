// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_ANIMATION_H
#define WB_ANIMATION_H

// The parts of an animation that only the library uses. The rest is in
// withbones/sprite.h.

#include <withbones/sprite.h>

wb_animation_t* wb_animation_alloc(void);
wb_animation_t* wb_animation_free(wb_animation_t* self);

// Fills in how the bone has moved at this time, with one entry for each kind of
// movement. They are laid out as wb_matrix_transform takes them.
void wb_animation_sample(wb_animation_t* self, float time, wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT]);
// The entry for a kind that does not move at all.
wb_vertex_t wb_animation_no_movement(wb_keyframe_type_t type);

// Returns false and keeps the old name if the new one is missing or too long.
bool wb_animation_set_name(wb_animation_t* self, const char* name);
const char* wb_animation_get_name(wb_animation_t* self);
void wb_animation_set_length(wb_animation_t* self, float length);
float wb_animation_get_length(wb_animation_t* self);

#endif
