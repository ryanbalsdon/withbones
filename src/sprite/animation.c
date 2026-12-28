// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// How an animation works
//
// An animation says how one layer moves. It is a list of keyframes, and each one
// holds one kind of movement, such as rotation, at one time.
//
// wb_animation_move_layer works out every kind of movement at any time, by blending
// between the keyframes on each side of it. A kind with no keyframes changes nothing.
// The layer adds up the movements when several of its animations play together.

#include "animation.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "json.h"

WB_DEFINE_ARRAY(keyframes, wb_keyframe_t*)

struct wb_animation {
  char name[WB_NAME_SIZE];
  int layer;    // the one it moves, as a place in the sprite's list
  float length; // in seconds
  bool do_loop;

  bool selected;
  float start_offset; // in seconds, added to the time it is sampled at

  keyframes_t keyframes; // of every kind, in the order they were added
};

static wb_vertex_t blend(const wb_keyframe_t* from, const wb_keyframe_t* to, float time);
static float ease(float amount, bool out, bool in);
static float lerp(float from, float to, float amount);
static bool keyframe_to_json(const wb_keyframe_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object);

// ---- Create and free ----

wb_animation_t* wb_animation_alloc(int layer)
{
  wb_animation_t* self = calloc(1, sizeof(*self));
  if (self == NULL) return NULL;
  wb_animation_set_name(self, "Unnamed Animation");
  self->layer = layer;
  self->length = 2.0f;
  return self;
}

wb_animation_t* wb_animation_free(wb_animation_t* self)
{
  if (self == NULL) return NULL;
  for (int i = 0; i < keyframes_count(&self->keyframes); ++i)
    free(keyframes_get(&self->keyframes, i));
  keyframes_free(&self->keyframes);
  free(self);
  return NULL;
}

// ---- Move ----

void wb_animation_move_layer(wb_animation_t* self, const wb_layers_t* layers, float time)
{
  if (!self->selected) return;
  wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(self, time + self->start_offset, movements);
  wb_layer_add_movements(wb_layers_get(layers, self->layer), movements);
}

void wb_animation_sample(wb_animation_t* self, float time, wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT])
{
  if (self->do_loop && self->length > 0 && time >= self->length) time = fmodf(time, self->length);

  // Find the keyframes on each side of the time. One exactly on it is both.
  const wb_keyframe_t *before[WB_KEYFRAME_TYPE_COUNT] = {0}, *after[WB_KEYFRAME_TYPE_COUNT] = {0};
  for (int i = 0; i < keyframes_count(&self->keyframes); i++)
  {
    const wb_keyframe_t* keyframe = keyframes_get(&self->keyframes, i);
    int type = keyframe->type;
    if (type < 0 || type >= WB_KEYFRAME_TYPE_COUNT) continue;
    float earliest = before[type] != NULL ? before[type]->time : 0;
    float latest = after[type] != NULL ? after[type]->time : self->length;
    if (keyframe->time <= time && keyframe->time >= earliest) before[type] = keyframe;
    if (keyframe->time >= time && keyframe->time <= latest) after[type] = keyframe;
  }

  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
  {
    // Hold the first keyframe until its time, and the last one after it.
    const wb_keyframe_t* from = before[type] != NULL ? before[type] : after[type];
    const wb_keyframe_t* to = after[type] != NULL ? after[type] : before[type];
    movements[type] = from != NULL ? blend(from, to, time) : wb_layer_no_movement(type);
  }
}

// ---- Select ----

void wb_animation_select(wb_animation_t* self, float start_offset)
{
  if (self->selected) return;
  self->selected = true;
  self->start_offset = start_offset;
}

void wb_animation_deselect(wb_animation_t* self)
{
  self->selected = false;
}

// ---- Build ----

wb_keyframe_t* wb_animation_new_keyframe(wb_animation_t* self, wb_keyframe_type_t keyframe_type,
                                         float keyframe_time)
{
  wb_keyframe_t* new_keyframe = calloc(1, sizeof(wb_keyframe_t));
  if (new_keyframe == NULL) return NULL;
  if (!keyframes_add(&self->keyframes, new_keyframe))
  {
    free(new_keyframe);
    return NULL;
  }
  new_keyframe->time = keyframe_time;
  new_keyframe->type = keyframe_type;

  return new_keyframe;
}

bool wb_animation_set_name(wb_animation_t* self, const char* name)
{
  return wb_copy_name(self->name, name);
}

const char* wb_animation_get_name(wb_animation_t* self)
{
  return self->name;
}

int wb_animation_get_layer(const wb_animation_t* self)
{
  return self->layer;
}

void wb_animation_set_length(wb_animation_t* self, float length)
{
  self->length = length;
}

float wb_animation_get_length(wb_animation_t* self)
{
  return self->length;
}

void wb_animation_set_looping(wb_animation_t* self, bool do_loop)
{
  self->do_loop = do_loop;
}

// ---- Find ----

bool wb_animation_is_named(const wb_animation_t* self, const char* name)
{
  return name != NULL && strcmp(self->name, name) == 0;
}

wb_animation_t* wb_animations_find(const wb_animations_t* animations, const char* name, int layer)
{
  for (int i = 0; i < wb_animations_count(animations); i++)
  {
    wb_animation_t* animation = wb_animations_get(animations, i);
    if (animation->layer == layer && wb_animation_is_named(animation, name)) return animation;
  }
  return NULL;
}

// ---- Load and save ----

bool wb_animation_to_json(wb_animation_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  if (!yyjson_mut_obj_add_str(doc, object, "name", self->name) ||
      !yyjson_mut_obj_add_float(doc, object, "length", self->length) ||
      !yyjson_mut_obj_add_int(doc, object, "doLoop", self->do_loop))
    return false;

  yyjson_mut_val* keyframes = yyjson_mut_obj_add_arr(doc, object, "keyframes");
  for (int i = 0; i < keyframes_count(&self->keyframes); i++)
  {
    yyjson_mut_val* keyframe = yyjson_mut_arr_add_obj(doc, keyframes);
    if (keyframe == NULL) return false;
    if (!keyframe_to_json(keyframes_get(&self->keyframes, i), doc, keyframe)) return false;
  }
  return keyframes != NULL;
}

wb_animation_t* wb_animation_from_json(wb_animation_t* self, yyjson_val* object)
{
  const char* name = yyjson_get_str(yyjson_obj_get(object, "name"));
  if (!wb_animation_set_name(self, name)) return NULL;
  self->length = wb_yyjson_get_float(object, "length");
  self->do_loop = wb_yyjson_get_int(object, "doLoop");

  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "keyframes"), i, count, data)
  {
    wb_keyframe_t* keyframe =
        wb_animation_new_keyframe(self, wb_yyjson_get_int(data, "type"), wb_yyjson_get_float(data, "time"));
    if (keyframe == NULL) return NULL;
    keyframe->x = wb_yyjson_get_float(data, "x");
    keyframe->y = wb_yyjson_get_float(data, "y");
    keyframe->z = wb_yyjson_get_float(data, "z");
    keyframe->ease_in = wb_yyjson_get_int(data, "easeIn");
    keyframe->ease_out = wb_yyjson_get_int(data, "easeOut");
  }

  return self;
}

// ---- Helpers ----

static wb_vertex_t blend(const wb_keyframe_t* from, const wb_keyframe_t* to, float time)
{
  float duration = to->time - from->time;
  float amount = duration == 0 ? 0 : (time - from->time) / duration;
  amount = ease(amount, from->ease_out, to->ease_in);
  return (wb_vertex_t){.x = lerp(from->x, to->x, amount),
                       .y = lerp(from->y, to->y, amount),
                       .z = lerp(from->z, to->z, amount)};
}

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

static float lerp(float from, float to, float amount)
{
  return from + amount * (to - from);
}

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
