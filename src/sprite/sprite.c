// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// How a sprite works
//
// A sprite is a picture cut into pieces that move on bones, like a paper puppet.
// wb_sprite_render_to_mesh poses the bones for one moment in time and turns the
// pieces into triangles.
//
// Each piece is called a layer and has its own bone. Layers form a tree, so moving
// the torso also moves the arms. A sprite can have several trees. Playing "walk"
// plays the animation with that name in every layer that has one. An animation holds
// keyframes, which say where one layer's bone is at certain times.
//
// All of the layers are in one list, and each one knows its parent's place in it. All of
// the animations are in another, and each one knows the place of the layer it moves.
// Their keyframes are in a third, and each animation knows which run of it is its own.
//
// wb_sprite_render_to_mesh does everything below, for the sprite's current time:
//
// 1. Sample the selected animations (animation.c). Each kind of movement, such as
//    rotation or scale, is blended between the keyframes on each side of the time. When
//    several animations move one layer, it combines them (layer.c). Movements add up and
//    scales multiply.
// 2. Build a matrix for each bone (layer.c). This is its parent's matrix with its
//    own movement on top. Parents come first in the list, so theirs is ready.
// 3. Stretch each piece between the bones (layer.c). Each corner can stick to its
//    own bone, follow another layer's or go halfway. That is what makes a knee
//    bend smoothly instead of coming apart. See wb_sprite_follow.
// 4. Add the triangles to one mesh (mesh.c), lowest render order first. That order
//    has nothing to do with the tree, so an arm can be behind its own torso.
//
// The mesh is plain numbers, so anything can draw it. opengl.c does so with
// OpenGL.

#include <withbones/sprite.h>
#include "animation.h"
#include "layer.h"
#include "json.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>

struct wb_sprite {
  wb_layers_t layers;         // of every tree, with parents before their children
  wb_animations_t animations; // of every layer
  wb_keyframes_t keyframes;   // of every animation, in the same order
  float scale;                // the size of the whole picture
  float time;                 // in seconds

  // What the last draw made. Callers only borrow it. The sprite keeps it so that the
  // next draw can use the same memory, and so that wb_sprite_free can free it.
  wb_mesh_t* mesh;
};

static wb_sprite_t* read_sprite(wb_sprite_t* self, yyjson_val* object);
static bool read_layer(wb_sprite_t* self, yyjson_val* object, int parent);
static bool read_animations(wb_sprite_t* self, yyjson_val* object, int layer);
static bool read_keyframes(wb_sprite_t* self, yyjson_val* object, wb_animation_t* animation);
static bool read_follows(wb_sprite_t* self, yyjson_val* object);
static bool write_sprite(wb_sprite_t* self, yyjson_mut_doc* doc);
static bool write_layers(wb_sprite_t* self, int parent, yyjson_mut_doc* doc, yyjson_mut_val* list);
static bool write_animations(wb_sprite_t* self, int layer, yyjson_mut_doc* doc, yyjson_mut_val* list);
static bool is_usable_name(const char* name);
static wb_layer_t* new_layer(wb_sprite_t* self, int parent);
static wb_animation_t* new_animation(wb_sprite_t* self, int layer);
static bool add_keyframe(wb_sprite_t* self, wb_animation_t* animation, wb_keyframe_t keyframe);
static void free_contents(wb_sprite_t* self);
static int min(int a, int b);

// ---- Create and free ----

wb_sprite_t* wb_sprite_alloc(void)
{
  wb_sprite_t* self = calloc(1, sizeof(*self));
  if (self == NULL) return NULL;
  self->mesh = wb_mesh_alloc();
  if (self->mesh == NULL) return wb_sprite_free(self);
  self->scale = 1.0f;
  return self;
}

wb_sprite_t* wb_sprite_free(wb_sprite_t* self)
{
  if (self == NULL) return NULL;
  free_contents(self);
  wb_mesh_free(self->mesh);
  free(self);
  return NULL;
}

// ---- Draw ----

wb_mesh_t* wb_sprite_render_to_mesh(wb_sprite_t* self)
{
  const wb_layers_t* layers = &self->layers;
  int count = wb_layers_count(layers);

  // Add up how the selected animations move each layer.
  for (int i = 0; i < count; i++)
    wb_layer_clear_movements(wb_layers_get(layers, i));
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
    wb_animation_move_layer(wb_animations_get(&self->animations, i), &self->keyframes, layers, self->time);

  // Move every bone to where it should be.
  const wb_matrix_t transform = wb_matrix_scale(self->scale);
  for (int i = 0; i < count; i++)
    wb_layer_move_bone(wb_layers_get(layers, i), layers, &transform);

  // Stretch each piece between the bones.
  for (int i = 0; i < count; i++)
    wb_layer_place_corners(wb_layers_get(layers, i), layers);

  // Each pass adds the layers that share one render order, and finds the next order up.
  wb_mesh_remove_vertices(self->mesh);
  int order = INT_MIN;
  while (order < INT_MAX)
  {
    int next_order = INT_MAX;
    for (int i = 0; i < count; i++)
      next_order = min(next_order, wb_layer_render_pass(wb_layers_get(layers, i), self->mesh, order));
    order = next_order;
  }
  return self->mesh;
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

// Plays this animation and no others.
void wb_sprite_reset_animation_selection(wb_sprite_t* self, const char* name)
{
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
    wb_animation_deselect(wb_animations_get(&self->animations, i));
  wb_sprite_add_animation_selection(self, name, 0);
}

// Plays this animation together with the ones already selected.
void wb_sprite_add_animation_selection(wb_sprite_t* self, const char* name, float start_offset)
{
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_get(&self->animations, i);
    if (wb_animation_is_named(animation, name)) wb_animation_select(animation, start_offset);
  }
}

// ---- Build ----

wb_layer_t* wb_sprite_add_layer(wb_sprite_t* self, const char* name, const char* parent_layer_name)
{
  if (!is_usable_name(name)) return NULL;
  if (wb_sprite_get_layer(self, name) != NULL) return NULL;

  int parent = WB_NO_LAYER;
  if (parent_layer_name != NULL)
  {
    parent = wb_layers_find(&self->layers, parent_layer_name);
    if (parent == WB_NO_LAYER) return NULL;
  }
  wb_layer_t* layer = new_layer(self, parent);
  if (layer == NULL) return NULL;
  wb_layer_set_name(layer, name);
  return layer;
}

wb_layer_t* wb_sprite_get_layer(wb_sprite_t* self, const char* name)
{
  int index = wb_layers_find(&self->layers, name);
  if (index == WB_NO_LAYER) return NULL;
  return wb_layers_get(&self->layers, index);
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
  if (wb_animations_find(&self->animations, name, layer) != NULL) return false;
  wb_animation_t* animation = new_animation(self, layer);
  if (animation == NULL) return false;
  return wb_animation_set_name(animation, name);
}

bool wb_sprite_add_keyframe(wb_sprite_t* self, const char* animation_name, const char* layer_name,
                            wb_keyframe_t keyframe)
{
  int layer = wb_layers_find(&self->layers, layer_name);
  wb_animation_t* animation = wb_animations_find(&self->animations, animation_name, layer);
  if (animation == NULL) return false;
  return add_keyframe(self, animation, keyframe);
}

void wb_sprite_set_animation_looping(wb_sprite_t* self, const char* name, bool do_loop)
{
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_get(&self->animations, i);
    if (wb_animation_is_named(animation, name)) wb_animation_set_looping(animation, do_loop);
  }
}

float wb_sprite_get_animation_length(wb_sprite_t* self, const char* name)
{
  float length = 0;
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_get(&self->animations, i);
    if (wb_animation_is_named(animation, name)) length = fmaxf(length, wb_animation_get_length(animation));
  }
  return length;
}

void wb_sprite_set_animation_length(wb_sprite_t* self, const char* name, float length)
{
  if (!isfinite(length) || length <= 0) return;
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_get(&self->animations, i);
    if (wb_animation_is_named(animation, name)) wb_animation_set_length(animation, length);
  }
}

// ---- Load and save ----

// The parsed document lives in one block sized for the worst case.
wb_sprite_t* wb_sprite_load(wb_sprite_t* self, const char* text)
{
  if (self == NULL || text == NULL) return NULL;
  size_t length = strlen(text);
  size_t size = yyjson_read_max_memory_usage(length, 0);
  void* memory = size ? malloc(size) : NULL;
  if (memory == NULL) return NULL;
  yyjson_alc pool;
  yyjson_alc_pool_init(&pool, memory, size);
  // yyjson leaves the text alone unless asked to parse in place.
  yyjson_doc* doc = yyjson_read_opts((char*)text, length, 0, &pool, NULL);
  wb_sprite_t* result = read_sprite(self, yyjson_doc_get_root(doc));
  free(memory);
  return result;
}

size_t wb_sprite_save(wb_sprite_t* self, char* buffer, size_t size)
{
  if (self == NULL || buffer == NULL || size == 0) return 0;
  buffer[0] = '\0';
  // Every key and value takes over four bytes of output on average, so a
  // document that outgrows this block would not fit the buffer either.
  size_t values = size / 4 + 1;
  const size_t overhead = 1024;
  if (values > (SIZE_MAX - overhead) / sizeof(yyjson_mut_val)) return 0;
  size_t bytes = values * sizeof(yyjson_mut_val) + overhead;
  void* memory = malloc(bytes);
  if (memory == NULL) return 0;
  yyjson_alc pool;
  yyjson_alc_pool_init(&pool, memory, bytes);
  yyjson_mut_doc* doc = yyjson_mut_doc_new(&pool);
  yyjson_mut_doc_set_val_pool_size(doc, values);
  size_t length = write_sprite(self, doc) ? yyjson_mut_write_buf(buffer, size, doc, 0, NULL) : 0;
  if (length == 0) buffer[0] = '\0';
  free(memory);
  return length;
}

// ---- Helpers ----

static wb_sprite_t* read_sprite(wb_sprite_t* self, yyjson_val* object)
{
  yyjson_val* list = yyjson_obj_get(object, "layers");
  if (!yyjson_is_arr(list)) return NULL;
  if (!yyjson_is_num(yyjson_obj_get(object, "scale"))) return NULL;

  // Load into a temporary sprite, so that a failed load leaves the current one alone.
  wb_sprite_t loaded = {0};
  size_t i, count;
  yyjson_val* data;
  bool worked = true;
  yyjson_arr_foreach(list, i, count, data) worked = worked && read_layer(&loaded, data, WB_NO_LAYER);
  yyjson_arr_foreach(list, i, count, data) worked = worked && read_follows(&loaded, data);
  if (!worked)
  {
    free_contents(&loaded);
    return NULL;
  }
  free_contents(self);
  self->layers = loaded.layers;
  self->animations = loaded.animations;
  self->keyframes = loaded.keyframes;
  self->scale = wb_yyjson_get_float(object, "scale");
  self->time = 0;
  return self;
}

// Reads a layer and everything below it. That puts parents first in the list.
static bool read_layer(wb_sprite_t* self, yyjson_val* object, int parent)
{
  int index = wb_layers_count(&self->layers);
  wb_layer_t* layer = new_layer(self, parent);
  if (layer == NULL) return false;
  if (wb_layer_from_json(layer, object) == NULL) return false;
  // Corners find the layers they follow by name, so no two can share one.
  if (wb_layers_find(&self->layers, wb_layer_get_name(layer)) != index) return false;
  if (!read_animations(self, object, index)) return false;

  size_t i, count;
  yyjson_val* child;
  yyjson_arr_foreach(yyjson_obj_get(object, "children"), i, count, child)
  {
    if (!read_layer(self, child, index)) return false;
  }
  return true;
}

// Reads one layer's animations. The object is the layer's.
static bool read_animations(wb_sprite_t* self, yyjson_val* object, int layer)
{
  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "animations"), i, count, data)
  {
    const char* name = yyjson_get_str(yyjson_obj_get(data, "name"));
    if (wb_animations_find(&self->animations, name, layer) != NULL) return false;
    wb_animation_t* animation = new_animation(self, layer);
    if (animation == NULL) return false;
    if (wb_animation_from_json(animation, data) == NULL) return false;
    if (!read_keyframes(self, data, animation)) return false;
  }
  return true;
}

// Reads one animation's keyframes. The object is the animation's.
static bool read_keyframes(wb_sprite_t* self, yyjson_val* object, wb_animation_t* animation)
{
  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "keyframes"), i, count, data)
  {
    if (!add_keyframe(self, animation, wb_keyframe_from_json(data))) return false;
  }
  return true;
}

// Reads which bones the corners follow, for a layer and everything below it. Every layer
// has to be loaded first, because a corner can follow any of them.
static bool read_follows(wb_sprite_t* self, yyjson_val* object)
{
  wb_layer_t* layer = wb_sprite_get_layer(self, yyjson_get_str(yyjson_obj_get(object, "name")));
  if (!wb_layer_follows_from_json(layer, &self->layers, object)) return false;

  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "children"), i, count, data)
  {
    if (!read_follows(self, data)) return false;
  }
  return true;
}

static bool write_sprite(wb_sprite_t* self, yyjson_mut_doc* doc)
{
  yyjson_mut_val* object = yyjson_mut_obj(doc);
  yyjson_mut_doc_set_root(doc, object);
  if (!yyjson_mut_obj_add_float(doc, object, "scale", self->scale)) return false;
  return write_layers(self, WB_NO_LAYER, doc, yyjson_mut_obj_add_arr(doc, object, "layers"));
}

// Writes the layers with this parent, and everything below them.
static bool write_layers(wb_sprite_t* self, int parent, yyjson_mut_doc* doc, yyjson_mut_val* list)
{
  if (list == NULL) return false;
  for (int i = 0; i < wb_layers_count(&self->layers); i++)
  {
    wb_layer_t* layer = wb_layers_get(&self->layers, i);
    if (wb_layer_get_parent(layer) != parent) continue;
    yyjson_mut_val* object = yyjson_mut_arr_add_obj(doc, list);
    if (object == NULL) return false;
    if (!wb_layer_to_json(layer, &self->layers, doc, object)) return false;
    if (!write_animations(self, i, doc, yyjson_mut_obj_add_arr(doc, object, "animations"))) return false;
    if (!write_layers(self, i, doc, yyjson_mut_obj_add_arr(doc, object, "children"))) return false;
  }
  return true;
}

static bool write_animations(wb_sprite_t* self, int layer, yyjson_mut_doc* doc, yyjson_mut_val* list)
{
  if (list == NULL) return false;
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_get(&self->animations, i);
    if (wb_animation_get_layer(animation) != layer) continue;
    yyjson_mut_val* object = yyjson_mut_arr_add_obj(doc, list);
    if (object == NULL) return false;
    if (!wb_animation_to_json(animation, &self->keyframes, doc, object)) return false;
  }
  return true;
}

static bool is_usable_name(const char* name)
{
  if (name == NULL || name[0] == '\0') return false;
  return strlen(name) < WB_NAME_SIZE;
}

static wb_layer_t* new_layer(wb_sprite_t* self, int parent)
{
  wb_layer_t* layer = wb_layer_alloc(parent);
  if (layer == NULL) return NULL;
  if (!wb_layers_add(&self->layers, layer)) return wb_layer_free(layer);
  return layer;
}

static wb_animation_t* new_animation(wb_sprite_t* self, int layer)
{
  wb_animation_t* animation = wb_animation_alloc(layer, wb_keyframes_count(&self->keyframes));
  if (animation == NULL) return NULL;
  if (!wb_animations_add(&self->animations, animation)) return wb_animation_free(animation);
  return animation;
}

// Puts it after the animation's others, which moves along the keyframes of later animations.
static bool add_keyframe(wb_sprite_t* self, wb_animation_t* animation, wb_keyframe_t keyframe)
{
  if (!wb_keyframes_insert(&self->keyframes, wb_animation_keyframes_end(animation), keyframe)) return false;
  wb_animation_grow_keyframes(animation);
  for (int i = wb_animations_count(&self->animations) - 1; i >= 0; i--)
  {
    wb_animation_t* later = wb_animations_get(&self->animations, i);
    if (later == animation) break;
    wb_animation_shift_keyframes(later);
  }
  return true;
}

static void free_contents(wb_sprite_t* self)
{
  for (int i = 0; i < wb_layers_count(&self->layers); ++i)
    wb_layer_free(wb_layers_get(&self->layers, i));
  for (int i = 0; i < wb_animations_count(&self->animations); ++i)
    wb_animation_free(wb_animations_get(&self->animations, i));
  wb_layers_free(&self->layers);
  wb_animations_free(&self->animations);
  wb_keyframes_free(&self->keyframes);
}

static int min(int a, int b)
{
  return a < b ? a : b;
}
