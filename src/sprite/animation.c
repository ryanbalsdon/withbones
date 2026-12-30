// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See LICENSE.

// How an animation works
//
// An animation says how one layer moves. It has a run of keyframes in the sprite's
// list, and each one holds one kind of movement, such as rotation, at one time.
//
// wb_animation_move_layer works out every kind of movement at any time, by blending
// between the keyframes on each side of it. A kind with no keyframes changes nothing.
// The layer adds up the movements when several of its animations play together.

#include "animation.h"
#include <math.h>
#include <string.h>

// The keyframes on each side of a time, for each kind of movement. One exactly on it is both. They are
// NULL until the first keyframe of that kind.
typedef struct {
  const wb_keyframe_t *before[WB_KEYFRAME_TYPE_COUNT], *after[WB_KEYFRAME_TYPE_COUNT];
} neighbours_t;

static float time_in_loop(const wb_animation_t* self, float time);
static neighbours_t find_neighbours(const wb_animation_t* self, const wb_keyframes_t* keyframes, float time);
static wb_vertex_t blend(const wb_keyframe_t* from, const wb_keyframe_t* to, float time);
static float ease(wb_easing_t easing, float amount);
static float lerp(float from, float to, float amount);

// ---- Create ----

wb_animation_t wb_animation_make(int layer, int first_keyframe)
{
  return (wb_animation_t){
      .name = "Unnamed Animation", .layer = layer, .length = 2, .first_keyframe = first_keyframe};
}

// ---- Move ----

void wb_animation_move_layer(const wb_animation_t* self, const wb_keyframes_t* keyframes,
                             const wb_layers_t* layers, float time)
{
  if (!self->selected) return;
  time = time_in_loop(self, time + self->start_offset);
  const neighbours_t neighbours = find_neighbours(self, keyframes, time);
  wb_layer_t* layer = wb_layers_at(layers, self->layer);
  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
  {
    const wb_keyframe_t *from = neighbours.before[type], *to = neighbours.after[type];
    if (from != NULL) wb_layer_add_movement(layer, type, blend(from, to, time));
  }
}

void wb_animation_sample(const wb_animation_t* self, const wb_keyframes_t* keyframes, float time,
                         wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT])
{
  time = time_in_loop(self, time);
  const neighbours_t neighbours = find_neighbours(self, keyframes, time);
  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
  {
    const wb_keyframe_t *from = neighbours.before[type], *to = neighbours.after[type];
    movements[type] = from != NULL ? blend(from, to, time) : wb_layer_no_movement(type);
  }
}

static float time_in_loop(const wb_animation_t* self, float time)
{
  if (self->do_loop && self->length > 0 && time >= self->length) return fmodf(time, self->length);
  return time;
}

// The keyframes are in order of time, so this can stop once every kind that has started has both.
static neighbours_t find_neighbours(const wb_animation_t* self, const wb_keyframes_t* keyframes, float time)
{
  neighbours_t found = {0};
  const wb_keyframe_t **before = found.before, **after = found.after;
  int unfinished = 0;
  float latest = time;
  for (int i = 0; i < self->keyframe_count; i++)
  {
    const wb_keyframe_t* keyframe = wb_keyframes_at(keyframes, self->first_keyframe + i);
    const int type = keyframe->type;
    if (keyframe->time > time && keyframe->time > self->length) break;
    if (unfinished == 0 && keyframe->time > latest) break;
    if (type < 0 || type >= WB_KEYFRAME_TYPE_COUNT || keyframe->time < 0) continue;
    if (keyframe->time <= time)
    {
      // It stays there, unless there is another one to go to.
      if (before[type] == NULL) unfinished++;
      before[type] = after[type] = keyframe;
    }
    else if (before[type] != NULL && (after[type] == before[type] || after[type]->time == keyframe->time))
    {
      if (after[type] == before[type]) unfinished--;
      after[type] = keyframe;
      latest = keyframe->time;
    }
  }
  return found;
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

int wb_animation_first_keyframe(const wb_animation_t* self)
{
  return self->first_keyframe;
}

int wb_animation_keyframes_end(const wb_animation_t* self)
{
  return self->first_keyframe + self->keyframe_count;
}

void wb_animation_grow_keyframes(wb_animation_t* self)
{
  self->keyframe_count++;
}

void wb_animation_shrink_keyframes(wb_animation_t* self)
{
  self->keyframe_count--;
}

void wb_animation_shift_keyframes(wb_animation_t* self, int places)
{
  self->first_keyframe += places;
}

bool wb_animation_set_name(wb_animation_t* self, const char* name)
{
  return wb_copy_name(self->name, name);
}

const char* wb_animation_get_name(const wb_animation_t* self)
{
  return self->name;
}

int wb_animation_get_layer(const wb_animation_t* self)
{
  return self->layer;
}

void wb_animation_set_layer(wb_animation_t* self, int layer)
{
  self->layer = layer;
}

void wb_animation_set_length(wb_animation_t* self, float length)
{
  self->length = length;
}

float wb_animation_get_length(const wb_animation_t* self)
{
  return self->length;
}

void wb_animation_set_looping(wb_animation_t* self, bool do_loop)
{
  self->do_loop = do_loop;
}

bool wb_animation_is_looping(const wb_animation_t* self)
{
  return self->do_loop;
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
    wb_animation_t* animation = wb_animations_at(animations, i);
    if (animation->layer == layer && wb_animation_is_named(animation, name)) return animation;
  }
  return NULL;
}

// ---- Helpers ----

static wb_vertex_t blend(const wb_keyframe_t* from, const wb_keyframe_t* to, float time)
{
  float duration = to->time - from->time;
  float amount = duration == 0 ? 0 : (time - from->time) / duration;
  amount = ease(from->easing, amount);
  return (wb_vertex_t){.x = lerp(from->x, to->x, amount),
                       .y = lerp(from->y, to->y, amount),
                       .z = lerp(from->z, to->z, amount)};
}

// Turns how much of the time has passed into how much of the movement is done.
static float ease(wb_easing_t easing, float amount)
{
  const float pi = (float)M_PI;
  switch (easing)
  {
  case WB_EASING_IN_SINE:
    return 1 - cosf(amount * pi / 2);
  case WB_EASING_OUT_SINE:
    return sinf(amount * pi / 2);
  case WB_EASING_IN_OUT_SINE:
    return 0.5f - 0.5f * cosf(amount * pi);
  case WB_EASING_HOLD:
    return 0;
  default:
    return amount;
  }
}

static float lerp(float from, float to, float amount)
{
  return from + amount * (to - from);
}
