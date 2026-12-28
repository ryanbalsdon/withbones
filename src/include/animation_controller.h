// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_ANIMATION_CONTROLLER_H
#define WB_ANIMATION_CONTROLLER_H

// A layer's animations, and which of them are selected to play together.

#include "animation.h"

typedef struct wb_animation_controller wb_animation_controller_t;

wb_animation_controller_t* wb_animation_controller_alloc(void);
wb_animation_controller_t* wb_animation_controller_free(wb_animation_controller_t* self);

// Fills in how the bone has moved at this time, with every selected animation combined.
void wb_animation_controller_sample(wb_animation_controller_t* self, float time,
                                    wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT]);

wb_animation_t* wb_animation_controller_new_animation(wb_animation_controller_t* self, const char* name);
wb_animation_t* wb_animation_controller_get_animation(wb_animation_controller_t* self, const char* name);

// Adding an already selected animation keeps its original offset and applies it only once.
void wb_animation_controller_add_selection(wb_animation_controller_t* self, const char* name,
                                           float start_offset);
void wb_animation_controller_reset_selection(wb_animation_controller_t* self, const char* name);

#endif
