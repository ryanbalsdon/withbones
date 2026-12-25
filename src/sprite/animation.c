// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#include "animation.h"
#include <math.h>
#include <stdlib.h>
#include "json.h"
#include "storage.h"

WB_DEFINE_ARRAY(keyframes, wb_keyframe_t*)

struct wb_animation {
  float length;
  bool do_loop;

  keyframes_t keyframes;
  char* name;
};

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

wb_animation_t* wb_animation_free(wb_animation_t* self)
{
  for (int i = 0; i < self->keyframes.count; ++i) free(self->keyframes.items[i]);
  free(self->keyframes.items);
  free(self->name);
  free(self);
  return NULL;
}

void wb_animation_set_name(wb_animation_t* self, const char* name) { wb_set_string(&self->name, name); }
const char* wb_animation_get_name(wb_animation_t* self) { return self->name; }

void wb_animation_set_looping(wb_animation_t* self, bool do_loop) { self->do_loop = do_loop; }

wb_keyframe_t* wb_animation_new_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                         float keyframe_time)
{
  if (!keyframes_reserve_one(&self->keyframes)) return NULL;
  wb_keyframe_t* new_keyframe = calloc(1, sizeof(wb_keyframe_t));
  if (!new_keyframe) return NULL;
  self->keyframes.items[self->keyframes.count++] = new_keyframe;
  new_keyframe->time = keyframe_time;
  new_keyframe->type = keyframe_type;

  return new_keyframe;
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
  return type == WB_KEYFRAME_TYPE_SCALE ? (wb_frame_t){1, 1, 1} : (wb_frame_t){0, 0, 0};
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

// ---- Load and save ----

static bool keyframe_to_json(const wb_keyframe_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  return yyjson_mut_obj_add_float(doc, object, "x", self->x) &&
         yyjson_mut_obj_add_float(doc, object, "y", self->y) &&
         yyjson_mut_obj_add_float(doc, object, "z", self->z) &&
         yyjson_mut_obj_add_float(doc, object, "time", self->time) &&
         yyjson_mut_obj_add_int(doc, object, "easeIn", self->ease_in) &&
         yyjson_mut_obj_add_int(doc, object, "easeOut", self->ease_out) &&
         yyjson_mut_obj_add_int(doc, object, "type", self->type);
}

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
    if (!keyframe || !keyframe_to_json(self->keyframes.items[i], doc, keyframe)) return false;
  }
  return keyframes != NULL;
}

wb_animation_t* wb_animation_from_json(wb_animation_t* self, yyjson_val* object)
{
  const char* name = yyjson_get_str(yyjson_obj_get(object, "name"));
  if (!name) return NULL;
  wb_animation_set_name(self, name);
  self->length = wb_get_float(object, "length");
  self->do_loop = wb_get_int(object, "doLoop");

  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "keyframes"), i, count, data)
  {
    wb_keyframe_t* keyframe =
        wb_animation_new_keyframe(self, wb_get_int(data, "type"), wb_get_float(data, "time"));
    if (!keyframe) return NULL;
    keyframe->x = wb_get_float(data, "x");
    keyframe->y = wb_get_float(data, "y");
    keyframe->z = wb_get_float(data, "z");
    keyframe->ease_in = wb_get_int(data, "easeIn");
    keyframe->ease_out = wb_get_int(data, "easeOut");
  }

  return self;
}
