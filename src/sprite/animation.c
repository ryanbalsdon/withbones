/*
 *    Copyright 2014 Ryan Balsdon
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

#include <withbones/animation.h>
#include <withbones/types.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "json.h"
#include "storage.h"

WB_DEFINE_ARRAY(keyframes, wb_keyframe_t*)

struct wb_animation {
  float length;
  bool do_loop;

  keyframes_t keyframes;
  char* name;
};

void wb_animation_update_frame_to_blend(wb_animation_t* self, wb_frame_t* frame, wb_keyframe_t* keyframe0,
                                        wb_keyframe_t* keyframe1, float current_time,
                                        wb_keyframe_type_t keyframe_type);
wb_keyframe_t* wb_animation_next_or_current_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                                     float current_time);
wb_keyframe_t* wb_animation_previous_or_current_keyframe(wb_animation_t* self,
                                                         wb_keyframe_type_t keyframe_type,
                                                         float current_time);

static void free_keyframes(wb_animation_t* self) {
  for (int i = 0; i < self->keyframes.count; ++i) wb_keyframe_free(self->keyframes.items[i]);
  free(self->keyframes.items);
  self->keyframes = (keyframes_t){0};
}

wb_animation_t* wb_animation_alloc(void) {
  wb_animation_t* self = calloc(1, sizeof(*self));
  if (!self) return NULL;
  if (!wb_set_string(&self->name, "Unnamed Animation")) {
    free(self);
    return NULL;
  }
  self->length = 2.0f;
  return self;
}

wb_animation_t* wb_animation_reset(wb_animation_t* self) {
  free_keyframes(self);
  self->length = 2.0f;
  self->do_loop = NO;

  wb_animation_set_name(self, "Unnamed Animation");

  return self;
}
wb_animation_t* wb_animation_free(wb_animation_t* self) {
  free_keyframes(self);
  free(self->name);
  free(self);

  return NULL;
}

void wb_animation_set_name(wb_animation_t* self, const char* name) { wb_set_string(&self->name, name); }
const char* wb_animation_get_name(wb_animation_t* self) { return self->name; }

void wb_animation_set_looping(wb_animation_t* self, bool do_loop) { self->do_loop = do_loop; }

bool wb_animation_get_looping(wb_animation_t* self) { return self->do_loop; }

wb_keyframe_t* wb_animation_new_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                         float keyframe_time) {

  if (!keyframes_reserve_one(&self->keyframes)) return NULL;
  wb_keyframe_t* new_keyframe = wb_keyframe_alloc();
  if (!new_keyframe) return NULL;
  self->keyframes.items[self->keyframes.count++] = new_keyframe;
  new_keyframe->time = keyframe_time;
  new_keyframe->type = keyframe_type;

  return new_keyframe;
}

void wb_animation_delete_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                  float keyframe_time) {
  wb_keyframe_t* keyframe_to_delete = wb_animation_closest_keyframe(self, keyframe_type, keyframe_time);
  if (!keyframe_to_delete) return;
  keyframes_t* keys = &self->keyframes;
  for (int i = 0; i < keys->count; ++i) {
    if (keys->items[i] != keyframe_to_delete) continue;
    wb_keyframe_free(keyframe_to_delete);
    keys->count--;
    memmove(&keys->items[i], &keys->items[i + 1], (keys->count - i) * sizeof(*keys->items));
    return;
  }
}

wb_keyframe_t* wb_animation_closest_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                             float current_time) {

  float keyframe_distance = self->length;
  wb_keyframe_t* closest_keyframe = nil;
  if (self->keyframes.count == 0) return nil;

  for (int i = 0; i < self->keyframes.count; i++) {
    wb_keyframe_t* keyframe = self->keyframes.items[i];
    if (keyframe->type != keyframe_type) continue;

    float dist = fabsf(current_time - keyframe->time);
    if (dist < keyframe_distance) {
      keyframe_distance = dist;
      closest_keyframe = keyframe;
    }
  }

  return closest_keyframe;
}

wb_keyframe_t* wb_animation_next_or_current_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                                     float current_time) {

  float next_keyframe_time = self->length;
  wb_keyframe_t* next_keyframe = nil;
  if (self->keyframes.count == 0) return nil;

  for (int i = 0; i < self->keyframes.count; i++) {
    wb_keyframe_t* keyframe = self->keyframes.items[i];
    if (keyframe->type != keyframe_type) continue;

    if (keyframe->time >= current_time && keyframe->time <= next_keyframe_time) {
      next_keyframe_time = keyframe->time;
      next_keyframe = keyframe;
    }
  }

  return next_keyframe;
}

wb_keyframe_t* wb_animation_previous_or_current_keyframe(wb_animation_t* self,
                                                         wb_keyframe_type_t keyframe_type,
                                                         float current_time) {

  float previous_keyframe_time = 0.0f;
  wb_keyframe_t* previous_keyframe = nil;
  if (self->keyframes.count == 0) return nil;

  for (int i = 0; i < self->keyframes.count; i++) {
    wb_keyframe_t* keyframe = self->keyframes.items[i];
    if (keyframe->type != keyframe_type) continue;

    if (keyframe->time <= current_time && keyframe->time >= previous_keyframe_time) {
      previous_keyframe_time = keyframe->time;
      previous_keyframe = keyframe;
    }
  }

  return previous_keyframe;
}

void wb_animation_update_current_frame(wb_animation_t* self, wb_frame_t current_frame[WB_KEYFRAME_TYPE_COUNT],
                                       float current_time) {
  if (self->do_loop && self->length > 0 && current_time >= self->length)
    current_time = fmodf(current_time, self->length);

  for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++) {
    wb_keyframe_t* next_keyframe = wb_animation_next_or_current_keyframe(self, i, current_time);
    wb_keyframe_t* previous_keyframe = wb_animation_previous_or_current_keyframe(self, i, current_time);

    wb_animation_update_frame_to_blend(self, &current_frame[i], previous_keyframe, next_keyframe,
                                       current_time, i);
  }
}

void wb_animation_update_frame_to_blend(wb_animation_t* self, wb_frame_t* new_frame, wb_keyframe_t* keyframe0,
                                        wb_keyframe_t* keyframe1, float current_time,
                                        wb_keyframe_type_t keyframe_type) {

  float distance, point0, point1;

  if (keyframe0 != nil && keyframe1 == nil) {
    new_frame->x = keyframe0->x;
    new_frame->y = keyframe0->y;
    new_frame->z = keyframe0->z;
    return;
  }
  if (keyframe0 == nil && keyframe1 != nil) {
    new_frame->x = keyframe1->x;
    new_frame->y = keyframe1->y;
    new_frame->z = keyframe1->z;
    return;
  } else if (keyframe0 == nil && keyframe1 == nil) {
    if ((keyframe_type == WB_KEYFRAME_TYPE_COLOUR) || (keyframe_type == WB_KEYFRAME_TYPE_ALPHA) ||
        (keyframe_type == WB_KEYFRAME_TYPE_SCALE)) {
      new_frame->x = 1.0f;
      new_frame->y = 1.0f;
      new_frame->z = 1.0f;
    } else {
      new_frame->x = 0.0f;
      new_frame->y = 0.0f;
      new_frame->z = 0.0f;
    }
    return;
  }

  float time_last = keyframe0->time;
  float time_next = keyframe1->time;
  float time_ratio = 0.0f;
  if ((time_next - time_last) == 0)
    time_ratio = 0.0f;
  else
    time_ratio = (current_time - time_last) / (time_next - time_last);
  for (int i = 0; i < 3; i++) {
    if (i == 0) {
      point0 = keyframe0->x;
      point1 = keyframe1->x;
    } else if (i == 1) {
      point0 = keyframe0->y;
      point1 = keyframe1->y;
    } else if (i == 2) {
      point0 = keyframe0->z;
      point1 = keyframe1->z;
    }

    float distance_ratio = time_ratio;
    if (keyframe0->ease_out == YES && keyframe1->ease_in == NO)
      distance_ratio = 1.0f - cosf(time_ratio * (float)M_PI / 2.0f);
    else if (keyframe0->ease_out == NO && keyframe1->ease_in == YES)
      distance_ratio = sinf(time_ratio * (float)M_PI / 2.0f);
    else if (keyframe0->ease_out == YES && keyframe1->ease_in == YES)
      distance_ratio = 0.5f - 0.5f * cosf(time_ratio * (float)M_PI);
    distance = point1 - point0;

    if (i == 0)
      new_frame->x = point0 + distance_ratio * distance;
    else if (i == 1)
      new_frame->y = point0 + distance_ratio * distance;
    else if (i == 2)
      new_frame->z = point0 + distance_ratio * distance;
  }
}

void wb_animation_set_length(wb_animation_t* self, float length) { self->length = length; }
float wb_animation_get_length(wb_animation_t* self) { return self->length; }

int wb_animation_keyframe_count(wb_animation_t* self) { return self->keyframes.count; }

bool wb_animation_to_json(wb_animation_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object) {
  if (!yyjson_mut_obj_add_str(doc, object, "name", self->name) ||
      !yyjson_mut_obj_add_float(doc, object, "length", self->length) ||
      !yyjson_mut_obj_add_int(doc, object, "doLoop", self->do_loop))
    return false;

  yyjson_mut_val* keyframes = yyjson_mut_obj_add_arr(doc, object, "keyframes");
  for (int i = 0; i < self->keyframes.count; i++) {
    yyjson_mut_val* keyframe = yyjson_mut_arr_add_obj(doc, keyframes);
    if (!keyframe || !wb_keyframe_to_json(self->keyframes.items[i], doc, keyframe)) return false;
  }
  return keyframes != NULL;
}

wb_animation_t* wb_animation_from_json(wb_animation_t* self, yyjson_val* object) {
  const char* name = yyjson_get_str(yyjson_obj_get(object, "name"));
  if (!name) return NULL;
  wb_animation_reset(self);
  wb_animation_set_name(self, name);
  self->length = wb_get_float(object, "length");
  self->do_loop = wb_get_int(object, "doLoop");

  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "keyframes"), i, count, data) {
    wb_keyframe_t* keyframe = wb_animation_new_keyframe(self, 0, 0.0f);
    if (!keyframe || !wb_keyframe_from_json(keyframe, data)) return NULL;
  }

  return self;
}
