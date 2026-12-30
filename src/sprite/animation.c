// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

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

static wb_vertex_t blend(const wb_keyframe_t* from, const wb_keyframe_t* to, float time);
static float progress(float amount, wb_leave_t leave, wb_enter_t enter);
static float ease(float amount);
static float smoothstep(float amount);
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
  wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(self, keyframes, time + self->start_offset, movements);
  wb_layer_add_movements(wb_layers_at(layers, self->layer), movements);
}

void wb_animation_sample(const wb_animation_t* self, const wb_keyframes_t* keyframes, float time,
                         wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT])
{
  if (self->do_loop && self->length > 0 && time >= self->length) time = fmodf(time, self->length);

  // Find the keyframes on each side of the time. One exactly on it is both.
  const wb_keyframe_t *before[WB_KEYFRAME_TYPE_COUNT] = {0}, *after[WB_KEYFRAME_TYPE_COUNT] = {0};
  for (int i = 0; i < self->keyframe_count; i++)
  {
    const wb_keyframe_t* keyframe = wb_keyframes_at(keyframes, self->first_keyframe + i);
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
  amount = progress(amount, from->leave, to->enter);
  return (wb_vertex_t){.x = lerp(from->x, to->x, amount),
                       .y = lerp(from->y, to->y, amount),
                       .z = lerp(from->z, to->z, amount)};
}

// Turns how much of the time has passed into how much of the movement is done. It follows the way out
// of the first keyframe at the start, the way in to the second at the end, and is between the two on
// the way.
static float progress(float amount, wb_leave_t leave, wb_enter_t enter)
{
  if (leave == WB_LEAVE_HOLD) return 0;
  float leaving = leave == WB_LEAVE_EASE ? ease(amount) : amount;
  float entering = enter == WB_ENTER_EASE ? ease(amount) : amount;
  return lerp(leaving, entering, smoothstep(amount));
}

// Part of a sine wave, which starts and stops slowly.
static float ease(float amount)
{
  return 0.5f - 0.5f * cosf(amount * (float)M_PI);
}

// Goes from 0 to 1 and is flat at both ends, so that each end keeps the speed that its keyframe asks for.
static float smoothstep(float amount)
{
  return amount * amount * (3 - 2 * amount);
}

static float lerp(float from, float to, float amount)
{
  return from + amount * (to - from);
}
