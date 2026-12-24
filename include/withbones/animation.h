/*
 *    Copyright 2012 Ryan Balsdon
 *
 *    This file is part of the WithBones libraries.
 *
 *    WithBones is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation, either version 3 of the License, or
 *    (at your option) any later version.
 *
 *    WithBones is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with WithBones.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef WB_ANIMATION_H
#define WB_ANIMATION_H

/*
 wb_animation
 Animation Data

 This is a helper class for wb_sprite_t.
 */

#include <withbones/types.h>
#include <withbones/frame.h>
#include <withbones/keyframe.h>

typedef struct wb_animation wb_animation_t;

wb_animation_t* wb_animation_alloc(void);
wb_animation_t* wb_animation_reset(wb_animation_t* self);
wb_animation_t* wb_animation_free(wb_animation_t* self);

wb_keyframe_t* wb_animation_new_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                         float keyframe_time);
void wb_animation_delete_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                  float keyframe_time);
wb_keyframe_t* wb_animation_closest_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                             float current_time);
void wb_animation_update_current_frame(wb_animation_t* self, wb_frame_t current_frame[WB_KEYFRAME_TYPE_COUNT],
                                       float current_time);
int wb_animation_keyframe_count(wb_animation_t* self);

void wb_animation_set_looping(wb_animation_t* self, bool do_loop);
bool wb_animation_get_looping(wb_animation_t* self);

void wb_animation_set_length(wb_animation_t* self, float length);
float wb_animation_get_length(wb_animation_t* self);

void wb_animation_set_name(wb_animation_t* self, const char* name);
const char* wb_animation_get_name(wb_animation_t* self);

#endif /* WB_ANIMATION_H */
