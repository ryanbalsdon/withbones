// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// How a sprite works
//
// A sprite is a tree of layers. Each layer is a bone and a piece of the image that
// hangs from it, so moving the torso also moves the arms. A clip such as "walk"
// has one animation in each layer, with the same name. An animation holds
// keyframes, which say where the bone is at certain times.
//
// wb_sprite_render_to_mesh does everything below, for the sprite's current time:
//
// 1. Sample the keyframes (animation.c). Each kind, such as rotation or scale, is
//    blended between the keyframes on each side of the time. When several clips
//    are selected they are combined (animation_controller.c). Movements add up
//    and scales multiply.
// 2. Build a matrix for each bone (layer.c). This is its parent's matrix with its
//    own movement on top, so it works down the tree from the roots.
// 3. Stretch each piece between the bones (layer.c). Each corner can stick to its
//    own bone, to its parent or to a child, or go halfway. That is what makes a
//    knee bend smoothly instead of coming apart. See wb_follow_mode_t.
// 4. Add the triangles to one mesh (mesh.c), lowest render order first. That order
//    has nothing to do with the tree, so an arm can be behind its own torso.
//
// The mesh is plain numbers, so anything can draw it. wb_sprite_render does so with
// OpenGL, and the web viewer uses WebGL.

#include <withbones/sprite.h>
#include "layer_internal.h"
#ifndef WB_MESH_ONLY
#include "opengl.h"
#endif
#include "json.h"
#include "storage.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>

WB_DEFINE_ARRAY(root_layers, wb_layer_t*)

struct wb_sprite {
  root_layers_t layers;
  wb_mesh_t* mesh;
#ifndef WB_MESH_ONLY
  wb_texture_t* texture;
#endif
  float scale;
  float time;
};

static wb_layer_t* append_root(root_layers_t* layers)
{
  if (!root_layers_reserve_one(layers)) return NULL;
  wb_layer_t* layer = wb_layer_alloc();
  if (layer) layers->items[layers->count++] = layer;
  return layer;
}

static void free_roots(root_layers_t* layers)
{
  for (int i = 0; i < layers->count; ++i) wb_layer_free(layers->items[i]);
  free(layers->items);
  *layers = (root_layers_t){0};
}

wb_sprite_t* wb_sprite_alloc(void)
{
  wb_sprite_t* self = calloc(1, sizeof(*self));
  if (!self) return NULL;
  self->mesh = wb_mesh_alloc();
  self->scale = 1.0f;
  return self;
}

wb_sprite_t* wb_sprite_reset(wb_sprite_t* self)
{
  free_roots(&self->layers);
  wb_mesh_reset(self->mesh);
#ifndef WB_MESH_ONLY
  if (self->texture) self->texture = wb_texture_free(self->texture);
#endif
  self->scale = 1.0f;
  self->time = 0;
  return self;
}

wb_sprite_t* wb_sprite_free(wb_sprite_t* self)
{
  if (!self) return NULL;
  wb_sprite_reset(self);
  wb_mesh_free(self->mesh);
  free(self);
  return NULL;
}

static wb_sprite_t* read_sprite(wb_sprite_t* self, yyjson_val* object)
{
  yyjson_val* scale = yyjson_obj_get(object, "scale");
  yyjson_val* list = yyjson_obj_get(object, "layers");
  bool single = yyjson_obj_get(object, "animation_controller") != NULL;
  if (!single && !scale && !yyjson_arr_size(list)) return NULL;

  // Parse into temporary roots so a failed reload preserves the current sprite.
  root_layers_t layers = {0};
  bool valid = true;
  if (single)
  {
    wb_layer_t* layer = append_root(&layers);
    valid = layer && wb_layer_from_json(layer, object);
  }
  else
  {
    size_t i, count;
    yyjson_val* data;
    yyjson_arr_foreach(list, i, count, data)
    {
      wb_layer_t* layer = append_root(&layers);
      valid = layer && wb_layer_from_json(layer, data);
      if (!valid) break;
    }
  }
  if (!valid)
  {
    free_roots(&layers);
    return NULL;
  }
  wb_sprite_reset(self);
  self->layers = layers;
  if (scale) self->scale = wb_get_float(object, "scale");
  return self;
}

// The parsed document lives in one block sized for the worst case.
wb_sprite_t* wb_sprite_load(wb_sprite_t* self, const char* text)
{
  if (!self || !text) return NULL;
  size_t length = strlen(text);
  size_t size = yyjson_read_max_memory_usage(length, 0);
  void* memory = size ? malloc(size) : NULL;
  if (!memory) return NULL;
  yyjson_alc pool;
  yyjson_alc_pool_init(&pool, memory, size);
  // yyjson leaves the text alone unless asked to parse in place.
  yyjson_doc* doc = yyjson_read_opts((char*)text, length, 0, &pool, NULL);
  wb_sprite_t* result = read_sprite(self, yyjson_doc_get_root(doc));
  free(memory);
  return result;
}

static bool write_sprite(wb_sprite_t* self, yyjson_mut_doc* doc)
{
  yyjson_mut_val* object = yyjson_mut_obj(doc);
  yyjson_mut_doc_set_root(doc, object);
  if (!yyjson_mut_obj_add_float(doc, object, "scale", self->scale)) return false;
  yyjson_mut_val* list = yyjson_mut_obj_add_arr(doc, object, "layers");
  for (int i = 0; i < self->layers.count; ++i)
  {
    yyjson_mut_val* layer = yyjson_mut_arr_add_obj(doc, list);
    if (!layer || !wb_layer_to_json(self->layers.items[i], doc, layer)) return false;
  }
  return list != NULL;
}

size_t wb_sprite_save(wb_sprite_t* self, char* buffer, size_t size)
{
  if (!self || !buffer || !size) return 0;
  buffer[0] = 0;
  // Every key and value takes over four bytes of output on average, so a
  // document that outgrows this block would not fit the buffer either.
  size_t values = size / 4 + 1;
  const size_t overhead = 1024;
  if (values > (SIZE_MAX - overhead) / sizeof(yyjson_mut_val)) return 0;
  size_t bytes = values * sizeof(yyjson_mut_val) + overhead;
  void* memory = malloc(bytes);
  if (!memory) return 0;
  yyjson_alc pool;
  yyjson_alc_pool_init(&pool, memory, bytes);
  yyjson_mut_doc* doc = yyjson_mut_doc_new(&pool);
  yyjson_mut_doc_set_val_pool_size(doc, values);
  size_t length = write_sprite(self, doc) ? yyjson_mut_write_buf(buffer, size, doc, 0, NULL) : 0;
  if (!length) buffer[0] = 0;
  free(memory);
  return length;
}

wb_layer_t* wb_sprite_get_layer(wb_sprite_t* self, const char* name)
{
  for (int i = 0; i < self->layers.count; ++i)
  {
    wb_layer_t* layer = self->layers.items[i];
    wb_layer_t* found = wb_layer_find_layer_with_name(layer, name);
    if (found) return found;
  }
  return NULL;
}

wb_layer_t* wb_sprite_add_layer(wb_sprite_t* self, const char* name, const char* parent_layer_name)
{
  if (!name || !*name || wb_sprite_get_layer(self, name)) return NULL;
  wb_layer_t* layer;
  if (parent_layer_name)
  {
    wb_layer_t* parent = wb_sprite_get_layer(self, parent_layer_name);
    if (!parent) return NULL;
    layer = wb_layer_new_child(parent);
  }
  else
  {
    layer = append_root(&self->layers);
  }
  if (!layer) return NULL;
  wb_layer_set_name(layer, name);
  return layer;
}

wb_animation_t* wb_sprite_get_animation(wb_sprite_t* self, const char* name, const char* layer_name)
{
  wb_layer_t* layer = wb_sprite_get_layer(self, layer_name);
  return layer && name ? wb_layer_get_animation(layer, name) : NULL;
}

wb_animation_t* wb_sprite_add_animation(wb_sprite_t* self, const char* name, const char* layer_name)
{
  wb_layer_t* layer = wb_sprite_get_layer(self, layer_name);
  if (!layer || !name || !*name || wb_layer_get_animation(layer, name)) return NULL;
  return wb_layer_new_animation(layer, name);
}

static float track_length(wb_layer_t* layer, const char* name, const float* new_length)
{
  wb_animation_t* animation = wb_layer_get_animation(layer, name);
  if (animation && new_length) wb_animation_set_length(animation, *new_length);
  float length = animation ? wb_animation_get_length(animation) : 0;
  wb_layer_t* child;
  for (int i = 0; (child = wb_layer_child_at(layer, i)); ++i)
    length = fmaxf(length, track_length(child, name, new_length));
  return length;
}

float wb_sprite_get_animation_length(wb_sprite_t* self, const char* name)
{
  float length = 0;
  for (int i = 0; i < self->layers.count; ++i)
    length = fmaxf(length, track_length(self->layers.items[i], name, NULL));
  return length;
}

void wb_sprite_set_animation_length(wb_sprite_t* self, const char* name, float length)
{
  if (!isfinite(length) || length <= 0) return;
  for (int i = 0; i < self->layers.count; ++i) track_length(self->layers.items[i], name, &length);
}

void wb_sprite_add_animation_selection(wb_sprite_t* self, const char* name, float start_offset)
{
  for (int i = 0; i < self->layers.count; ++i)
    wb_layer_add_animation_selection(self->layers.items[i], name, start_offset);
}

void wb_sprite_remove_animation_selection(wb_sprite_t* self, const char* name)
{
  for (int i = 0; i < self->layers.count; ++i)
    wb_layer_remove_animation_selection(self->layers.items[i], name);
}

void wb_sprite_reset_animation_selection(wb_sprite_t* self, const char* name)
{
  for (int i = 0; i < self->layers.count; ++i)
    wb_layer_reset_animation_selection(self->layers.items[i], name);
}

void wb_sprite_set_time(wb_sprite_t* self, float time) { self->time = time; }

void wb_sprite_advance_time(wb_sprite_t* self, float delta) { self->time += delta; }

void wb_sprite_set_scale(wb_sprite_t* self, float scale) { self->scale = scale; }

wb_mesh_t* wb_sprite_render_to_mesh(wb_sprite_t* self)
{
  wb_matrix_t transform = wb_matrix_identity();
  transform.m11 = transform.m22 = self->scale;
  for (int i = 0; i < self->layers.count; ++i)
    wb_layer_internal_set_time(self->layers.items[i], self->time, transform);

  wb_mesh_begin_compiling(self->mesh);
  int order = INT_MIN;
  for (;;)
  {
    int next = order;
    for (int i = 0; i < self->layers.count; ++i)
      wb_layer_render_pass(self->layers.items[i], self->mesh, transform, order, &next);
    if (next == order) break;
    order = next;
  }
  wb_mesh_end_compiling(self->mesh);
  return self->mesh;
}

#ifndef WB_MESH_ONLY
bool wb_sprite_load_texture(wb_sprite_t* self, const char* texture_name)
{
  if (!texture_name || !*texture_name) return false;
  wb_texture_t* texture = wb_texture_alloc();
  wb_texture_load(texture, texture_name);
  if (!wb_texture_get_id(texture))
  {
    wb_texture_free(texture);
    return false;
  }
  if (self->texture) wb_texture_free(self->texture);
  self->texture = texture;
  return true;
}

wb_texture_t* wb_sprite_get_texture(wb_sprite_t* self) { return self->texture; }

void wb_sprite_render_to_data(wb_sprite_t* self, float* data, wb_size_t size)
{
  wb_rect_t visible = wb_rect(0, 0, self->scale * size.width / size.height, self->scale);
  wb_mesh_render_rect_to_data(wb_sprite_render_to_mesh(self), visible, data, size,
                              wb_texture_get_image(self->texture));
}

void wb_sprite_render_at_point(wb_sprite_t* self, wb_point_t lower_left)
{
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(self);
  glPushMatrix();
  glTranslatef(lower_left.x, lower_left.y, 0);
  wb_mesh_render_with_tex_id(mesh, wb_texture_get_id(self->texture));
  glPopMatrix();
}

void wb_sprite_render(wb_sprite_t* self) { wb_sprite_render_at_point(self, wb_point(0, 0)); }

void wb_sprite_render_with_center(wb_sprite_t* self, wb_point_t center)
{
  center.x -= self->scale / 2;
  center.y -= self->scale / 2;
  wb_sprite_render_at_point(self, center);
}
#endif
