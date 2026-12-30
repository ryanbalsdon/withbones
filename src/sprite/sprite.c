// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See LICENSE.

// How a sprite works
//
// A sprite is a picture cut into pieces that move on bones, like a paper puppet.
// wb_sprite_render_to_mesh poses the bones for one moment in time and turns the
// pieces into triangles.
//
// Each piece is called a layer and has its own bone. Layers form a tree, so moving
// the torso also moves the arms. A sprite can have several trees.
//
// Each layer has a layout, which says where it goes when nothing is playing. Playing "walk"
// plays the animation with that name in every layer that has one. An animation holds
// keyframes, which say how far one layer's bone is from its layout at certain times.
//
// All of the layers are in one list, and each one knows its parent's place in it. All of
// the animations are in another, and each one knows the place of the layer it moves.
// Their keyframes are in a third, and each animation knows which run of it is its own.
//
// wb_sprite_render_to_mesh does everything below, for the sprite's current time:
//
// 1. Sample the selected animations (animation.c). Each kind of movement, such as
//    rotation or scale, is blended between the keyframes on each side of the time. When
//    several animations move one layer, it combines them with its layout (layer.c).
//    Movements add up and scales multiply.
// 2. Build a matrix for each bone (layer.c). This is its parent's matrix with its
//    own movement on top. Parents come first in the list, so theirs is ready.
// 3. Stretch each piece between the bones (layer.c). Each corner can stick to its
//    own bone, follow another layer's or go halfway. That is what makes a knee
//    bend smoothly instead of coming apart. See wb_sprite_follow.
// 4. Add the triangles to one mesh (mesh.c), lowest z first. A layer's z is
//    added to its parent's, and can be below 0, so an arm can be behind its own torso.
//
// The mesh is plain numbers, so anything can draw it. opengl.c does so with
// OpenGL. Loading and saving are in json.c.

#include "sprite.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static bool is_usable_name(const char* name);
static bool sort_turns(wb_sprite_t* self);
static bool is_later(wb_turn_t a, wb_turn_t b);

// ---- Create and free ----

wb_sprite_t* wb_sprite_alloc(void)
{
  wb_sprite_t* self = calloc(1, sizeof(*self));
  if (self == NULL) return NULL;
  self->mesh = wb_mesh_alloc();
  if (self->mesh == NULL) return wb_sprite_free(self);
  self->image_size = wb_size(1, 1);
  self->scale = 1.0f;
  return self;
}

wb_sprite_t* wb_sprite_free(wb_sprite_t* self)
{
  if (self == NULL) return NULL;
  wb_sprite_free_contents(self);
  wb_mesh_free(self->mesh);
  free(self);
  return NULL;
}

// ---- Draw ----

wb_mesh_t* wb_sprite_render_to_mesh(wb_sprite_t* self)
{
  const wb_layers_t* layers = &self->layers;
  int count = wb_layers_count(layers);

  // Start from the layout, and add up how the selected animations move each layer.
  for (int i = 0; i < count; i++)
    wb_layer_start_movements(wb_layers_at(layers, i));
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
    wb_animation_move_layer(wb_animations_at(&self->animations, i), &self->keyframes, layers, self->time);

  // Move every bone to where it should be.
  const wb_matrix_t transform = wb_matrix_scale(self->scale);
  for (int i = 0; i < count; i++)
    wb_layer_move_bone(wb_layers_at(layers, i), layers, &transform);

  // Stretch each piece between the bones.
  for (int i = 0; i < count; i++)
    wb_layer_place_corners(wb_layers_at(layers, i), layers);

  // Add the pieces to the mesh from back to front.
  wb_mesh_remove_vertices(self->mesh);
  if (!sort_turns(self)) return self->mesh;
  wb_mesh_increase_capacity_to(self->mesh, count * WB_LAYER_MOST_VERTICES);
  for (int i = 0; i < count; i++)
    wb_layer_add_to_mesh(wb_layers_at(layers, wb_turns_get(&self->turns, i).layer), self->mesh);
  return self->mesh;
}

// Puts each turn after those that go before it. They are nearly always in order already from the last
// draw, and then this only looks at each one once. Returns false if memory runs out.
static bool sort_turns(wb_sprite_t* self)
{
  const int count = wb_layers_count(&self->layers);
  if (wb_turns_count(&self->turns) != count)
  {
    wb_turns_shrink_to(&self->turns, 0);
    if (!wb_turns_reserve(&self->turns, count)) return false;
    for (int i = 0; i < count; i++)
      wb_turns_add(&self->turns, (wb_turn_t){.layer = i});
  }
  for (int i = 0; i < count; i++)
  {
    wb_turn_t turn = wb_turns_get(&self->turns, i);
    turn.z = wb_layer_get_movement(wb_layers_at(&self->layers, turn.layer), WB_KEYFRAME_TYPE_Z).z;
    int place = i;
    while (place > 0 && is_later(wb_turns_get(&self->turns, place - 1), turn))
    {
      *wb_turns_at(&self->turns, place) = wb_turns_get(&self->turns, place - 1);
      place--;
    }
    *wb_turns_at(&self->turns, place) = turn;
  }
  return true;
}

// Layers with the same z are drawn in the order of the list.
static bool is_later(wb_turn_t a, wb_turn_t b)
{
  if (a.z != b.z) return a.z > b.z;
  return a.layer > b.layer;
}

// These only choose what to draw. Nothing moves until the next draw.

void wb_sprite_set_time(wb_sprite_t* self, float time)
{
  self->time = time;
}

void wb_sprite_set_scale(wb_sprite_t* self, float scale)
{
  self->scale = scale;
}

// Plays this animation and no others, or none at all.
void wb_sprite_reset_animation_selection(wb_sprite_t* self, const char* name)
{
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
    wb_animation_deselect(wb_animations_at(&self->animations, i));
  wb_sprite_add_animation_selection(self, name, 0);
}

// Plays this animation together with the ones already selected.
void wb_sprite_add_animation_selection(wb_sprite_t* self, const char* name, float start_offset)
{
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_at(&self->animations, i);
    if (wb_animation_is_named(animation, name)) wb_animation_select(animation, start_offset);
  }
}

// ---- Build ----

wb_layer_t* wb_sprite_add_layer(wb_sprite_t* self, const char* name, const char* parent_layer_name)
{
  if (!is_usable_name(name)) return NULL;
  int parent = WB_NO_LAYER;
  if (parent_layer_name != NULL)
  {
    parent = wb_layers_find(&self->layers, parent_layer_name);
    if (parent == WB_NO_LAYER) return NULL;
  }
  return wb_sprite_new_layer(self, name, parent);
}

wb_layer_t* wb_sprite_get_layer(wb_sprite_t* self, const char* name)
{
  int index = wb_layers_find(&self->layers, name);
  if (index == WB_NO_LAYER) return NULL;
  return wb_layers_at(&self->layers, index);
}

bool wb_sprite_follow(wb_sprite_t* self, const char* layer_name, int corner, const char* other_name,
                      bool halfway)
{
  wb_layer_t* layer = wb_sprite_get_layer(self, layer_name);
  int other = wb_layers_find(&self->layers, other_name);
  if (layer == NULL) return false;
  if (other_name != NULL && other == WB_NO_LAYER) return false;
  wb_layer_follow(layer, corner, other, halfway);
  return true;
}

bool wb_sprite_add_animation(wb_sprite_t* self, const char* name, const char* layer_name)
{
  if (!is_usable_name(name)) return false;
  int layer = wb_layers_find(&self->layers, layer_name);
  if (layer == WB_NO_LAYER) return false;
  return wb_sprite_new_animation(self, name, layer) != NULL;
}

bool wb_sprite_add_keyframe(wb_sprite_t* self, const char* animation_name, const char* layer_name,
                            wb_keyframe_t keyframe)
{
  int layer = wb_layers_find(&self->layers, layer_name);
  wb_animation_t* animation = wb_animations_find(&self->animations, animation_name, layer);
  if (animation == NULL) return false;
  return wb_sprite_new_keyframe(self, animation, keyframe);
}

void wb_sprite_set_animation_looping(wb_sprite_t* self, const char* name, bool do_loop)
{
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_at(&self->animations, i);
    if (wb_animation_is_named(animation, name)) wb_animation_set_looping(animation, do_loop);
  }
}

float wb_sprite_get_animation_length(wb_sprite_t* self, const char* name)
{
  float length = 0;
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_at(&self->animations, i);
    if (wb_animation_is_named(animation, name)) length = fmaxf(length, wb_animation_get_length(animation));
  }
  return length;
}

void wb_sprite_set_animation_length(wb_sprite_t* self, const char* name, float length)
{
  if (!isfinite(length) || length <= 0) return;
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_at(&self->animations, i);
    if (wb_animation_is_named(animation, name)) wb_animation_set_length(animation, length);
  }
}

// ---- For the rest of the library ----

bool wb_sprite_reserve(wb_sprite_t* self, wb_sprite_counts_t counts)
{
  if (!wb_layers_reserve(&self->layers, counts.layers)) return false;
  if (!wb_turns_reserve(&self->turns, counts.layers)) return false;
  if (!wb_animations_reserve(&self->animations, counts.animations)) return false;
  return wb_keyframes_reserve(&self->keyframes, counts.keyframes);
}

wb_layer_t* wb_sprite_new_layer(wb_sprite_t* self, const char* name, int parent)
{
  if (wb_layers_find(&self->layers, name) != WB_NO_LAYER) return NULL;
  wb_layer_t layer = wb_layer_make(parent);
  if (!wb_layer_set_name(&layer, name)) return NULL;
  if (!wb_layers_add(&self->layers, layer)) return NULL;
  return wb_layers_at(&self->layers, wb_layers_count(&self->layers) - 1);
}

wb_animation_t* wb_sprite_new_animation(wb_sprite_t* self, const char* name, int layer)
{
  if (wb_animations_find(&self->animations, name, layer) != NULL) return NULL;
  wb_animation_t animation = wb_animation_make(layer, wb_keyframes_count(&self->keyframes));
  if (!wb_animation_set_name(&animation, name)) return NULL;
  if (!wb_animations_add(&self->animations, animation)) return NULL;
  return wb_animations_at(&self->animations, wb_animations_count(&self->animations) - 1);
}

// Puts it after the animation's others that are not later, and moves along everything after that.
bool wb_sprite_new_keyframe(wb_sprite_t* self, wb_animation_t* animation, wb_keyframe_t keyframe)
{
  int place = wb_animation_keyframes_end(animation);
  while (place > wb_animation_first_keyframe(animation) &&
         wb_keyframes_at(&self->keyframes, place - 1)->time > keyframe.time)
    place--;
  if (!wb_keyframes_insert(&self->keyframes, place, keyframe)) return false;
  wb_animation_grow_keyframes(animation);
  for (int i = wb_animations_count(&self->animations) - 1; i >= 0; i--)
  {
    wb_animation_t* later = wb_animations_at(&self->animations, i);
    if (later == animation) break;
    wb_animation_shift_keyframes(later, 1);
  }
  return true;
}

void wb_sprite_free_contents(wb_sprite_t* self)
{
  wb_layers_free(&self->layers);
  wb_turns_free(&self->turns);
  wb_animations_free(&self->animations);
  wb_keyframes_free(&self->keyframes);
}

void wb_sprite_swap(wb_sprite_t* self, wb_sprite_t* other)
{
  const wb_sprite_t old = *self;
  *self = *other;
  *other = old;
  // Callers can still be borrowing the mesh, so each sprite keeps its own.
  other->mesh = self->mesh;
  self->mesh = old.mesh;
}

const wb_layers_t* wb_sprite_get_layers(const wb_sprite_t* self)
{
  return &self->layers;
}

const wb_animations_t* wb_sprite_get_animations(const wb_sprite_t* self)
{
  return &self->animations;
}

const wb_keyframes_t* wb_sprite_get_keyframes(const wb_sprite_t* self)
{
  return &self->keyframes;
}

const char* wb_sprite_get_image_file(const wb_sprite_t* self)
{
  return self->image_file[0] != '\0' ? self->image_file : NULL;
}

wb_size_t wb_sprite_get_image_size(const wb_sprite_t* self)
{
  return self->image_size;
}

float wb_sprite_get_scale(const wb_sprite_t* self)
{
  return self->scale;
}

// ---- Helpers ----

static bool is_usable_name(const char* name)
{
  if (name == NULL || name[0] == '\0') return false;
  return strlen(name) < WB_NAME_SIZE;
}
