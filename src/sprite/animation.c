// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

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

static void free_keyframes(wb_animation_t* self)
{
  for (int i = 0; i < self->keyframes.count; ++i) wb_keyframe_free(self->keyframes.items[i]);
  free(self->keyframes.items);
  self->keyframes = (keyframes_t){0};
}

wb_animation_t* wb_animation_alloc(void)
{
  wb_animation_t* self = calloc(1, sizeof(*self));
  if (!self) return NULL;
  if (!wb_set_string(&self->name, "Unnamed Animation"))
  {
    free(self);
    return NULL;
  }
  self->length = 2.0f;
  return self;
}

wb_animation_t* wb_animation_reset(wb_animation_t* self)
{
  free_keyframes(self);
  self->length = 2.0f;
  self->do_loop = false;

  wb_animation_set_name(self, "Unnamed Animation");

  return self;
}
wb_animation_t* wb_animation_free(wb_animation_t* self)
{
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
                                         float keyframe_time)
{

  if (!keyframes_reserve_one(&self->keyframes)) return NULL;
  wb_keyframe_t* new_keyframe = wb_keyframe_alloc();
  if (!new_keyframe) return NULL;
  self->keyframes.items[self->keyframes.count++] = new_keyframe;
  new_keyframe->time = keyframe_time;
  new_keyframe->type = keyframe_type;

  return new_keyframe;
}

void wb_animation_delete_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type, float keyframe_time)
{
  wb_keyframe_t* keyframe_to_delete = wb_animation_closest_keyframe(self, keyframe_type, keyframe_time);
  if (!keyframe_to_delete) return;
  keyframes_t* keys = &self->keyframes;
  for (int i = 0; i < keys->count; ++i)
  {
    if (keys->items[i] != keyframe_to_delete) continue;
    wb_keyframe_free(keyframe_to_delete);
    keys->count--;
    memmove(&keys->items[i], &keys->items[i + 1], (keys->count - i) * sizeof(*keys->items));
    return;
  }
}

wb_keyframe_t* wb_animation_closest_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                             float current_time)
{
  float closest_distance = self->length;
  wb_keyframe_t* closest = NULL;
  for (int i = 0; i < self->keyframes.count; i++)
  {
    wb_keyframe_t* keyframe = self->keyframes.items[i];
    float distance = fabsf(current_time - keyframe->time);
    if (keyframe->type == keyframe_type && distance < closest_distance)
    {
      closest_distance = distance;
      closest = keyframe;
    }
  }
  return closest;
}

// ---- Sampling ----

static float lerp(float from, float to, float amount) { return from + amount * (to - from); }

// Starts slowly when easing out of the first keyframe, and stops slowly when
// easing in to the second.
static float ease(float amount, bool out, bool in)
{
  const float pi = (float)M_PI;
  if (out && in) return 0.5f - 0.5f * cosf(amount * pi);
  if (out) return 1.0f - cosf(amount * pi / 2.0f);
  if (in) return sinf(amount * pi / 2.0f);
  return amount;
}

static wb_frame_t blend(const wb_keyframe_t* from, const wb_keyframe_t* to, float time)
{
  float duration = to->time - from->time;
  float amount = duration == 0 ? 0 : (time - from->time) / duration;
  amount = ease(amount, from->ease_out, to->ease_in);
  return (wb_frame_t){lerp(from->x, to->x, amount), lerp(from->y, to->y, amount),
                      lerp(from->z, to->z, amount)};
}

// What a track with no keyframes gives: a value that changes nothing.
static wb_frame_t neutral_frame(wb_keyframe_type_t type)
{
  bool multiplies =
      type == WB_KEYFRAME_TYPE_SCALE || type == WB_KEYFRAME_TYPE_COLOUR || type == WB_KEYFRAME_TYPE_ALPHA;
  return multiplies ? (wb_frame_t){1, 1, 1} : (wb_frame_t){0, 0, 0};
}

void wb_animation_update_current_frame(wb_animation_t* self, wb_frame_t current_frame[WB_KEYFRAME_TYPE_COUNT],
                                       float current_time)
{
  if (self->do_loop && self->length > 0 && current_time >= self->length)
    current_time = fmodf(current_time, self->length);

  // Find the keyframes on each side of the time. One exactly on it is both.
  const wb_keyframe_t *before[WB_KEYFRAME_TYPE_COUNT] = {0}, *after[WB_KEYFRAME_TYPE_COUNT] = {0};
  for (int i = 0; i < self->keyframes.count; i++)
  {
    const wb_keyframe_t* keyframe = self->keyframes.items[i];
    int type = keyframe->type;
    if (type < 0 || type >= WB_KEYFRAME_TYPE_COUNT) continue;
    float earliest = before[type] ? before[type]->time : 0;
    float latest = after[type] ? after[type]->time : self->length;
    if (keyframe->time <= current_time && keyframe->time >= earliest) before[type] = keyframe;
    if (keyframe->time >= current_time && keyframe->time <= latest) after[type] = keyframe;
  }

  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
  {
    // Hold the first keyframe until its time, and the last one after it.
    const wb_keyframe_t* from = before[type] ? before[type] : after[type];
    const wb_keyframe_t* to = after[type] ? after[type] : before[type];
    current_frame[type] = from ? blend(from, to, current_time) : neutral_frame(type);
  }
}

void wb_animation_set_length(wb_animation_t* self, float length) { self->length = length; }
float wb_animation_get_length(wb_animation_t* self) { return self->length; }

int wb_animation_keyframe_count(wb_animation_t* self) { return self->keyframes.count; }

bool wb_animation_to_json(wb_animation_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  if (!yyjson_mut_obj_add_str(doc, object, "name", self->name) ||
      !yyjson_mut_obj_add_float(doc, object, "length", self->length) ||
      !yyjson_mut_obj_add_int(doc, object, "doLoop", self->do_loop))
    return false;

  yyjson_mut_val* keyframes = yyjson_mut_obj_add_arr(doc, object, "keyframes");
  for (int i = 0; i < self->keyframes.count; i++)
  {
    yyjson_mut_val* keyframe = yyjson_mut_arr_add_obj(doc, keyframes);
    if (!keyframe || !wb_keyframe_to_json(self->keyframes.items[i], doc, keyframe)) return false;
  }
  return keyframes != NULL;
}

wb_animation_t* wb_animation_from_json(wb_animation_t* self, yyjson_val* object)
{
  const char* name = yyjson_get_str(yyjson_obj_get(object, "name"));
  if (!name) return NULL;
  wb_animation_reset(self);
  wb_animation_set_name(self, name);
  self->length = wb_get_float(object, "length");
  self->do_loop = wb_get_int(object, "doLoop");

  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "keyframes"), i, count, data)
  {
    wb_keyframe_t* keyframe = wb_animation_new_keyframe(self, 0, 0.0f);
    if (!keyframe || !wb_keyframe_from_json(keyframe, data)) return NULL;
  }

  return self;
}
