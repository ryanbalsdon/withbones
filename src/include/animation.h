// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_ANIMATION_H
#define WB_ANIMATION_H

#include <withbones/sprite.h>

// One kind of movement at one moment.
typedef struct {
  float x, y, z;
} wb_frame_t;

wb_animation_t* wb_animation_alloc(void);
wb_animation_t* wb_animation_free(wb_animation_t* self);

void wb_animation_set_name(wb_animation_t* self, const char* name);
const char* wb_animation_get_name(wb_animation_t* self);
void wb_animation_set_length(wb_animation_t* self, float length);
float wb_animation_get_length(wb_animation_t* self);

// Samples every kind of movement at a time.
void wb_animation_update_current_frame(wb_animation_t* self, wb_frame_t current_frame[WB_KEYFRAME_TYPE_COUNT],
                                       float current_time);

#endif
