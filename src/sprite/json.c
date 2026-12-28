// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// How sprites are loaded and saved
//
// wb_sprite_load builds a sprite from JSON text, and wb_sprite_save writes one as JSON
// text. This is the only file that knows what is in that text:
//
//   {"scale", "layers": [
//     {"name", "hidden", "render_order",
//      "vertices": [{"x", "y", "u", "v", "follows", "halfway"}],
//      "layout": {"pivot": {"x", "y"}, "position": {"x", "y"}, "rotation"},
//      "animations": [
//        {"name", "length", "doLoop",
//         "keyframes": [{"x", "y", "z", "time", "easeIn", "easeOut", "type"}]}],
//      "children": [more layers]}]}
//
// The vertices are what a layer is, the layout is where it goes, and the animations are how
// it moves from there. There are four vertices, one for each corner. "x" and "y" are its place
// in the layer's shape. "u" and "v" are its place in the image, from 0 at the lower left to 1.
// "follows" is the name of another layer.
//
// Every vertex needs its "u" and "v". Other numbers count as zero if they are missing. Lists
// with nothing in them are left out, apart from the first "layers".
//
// The functions that read and write each part are in the same order as the text.

#include "json.h"
#include <stdlib.h>
#include <string.h>
#include "sprite.h"

static bool read_sprite(wb_sprite_t* sprite, yyjson_val* object);
static void count_layers(yyjson_val* layers, wb_sprite_counts_t* counts);
static bool read_layer(wb_sprite_t* sprite, yyjson_val* object, int parent);
static bool read_vertices(wb_layer_t* layer, yyjson_val* list);
static wb_layout_t read_layout(yyjson_val* object);
static wb_point_t read_point(yyjson_val* object);
static bool read_animation(wb_sprite_t* sprite, yyjson_val* object, int layer);
static wb_keyframe_t read_keyframe(yyjson_val* object);
static bool read_follows(wb_sprite_t* sprite, yyjson_val* object);
static const char* get_string(yyjson_val* object, const char* key);
static float get_float(yyjson_val* object, const char* key);
static int get_int(yyjson_val* object, const char* key);

static bool write_sprite(const wb_sprite_t* sprite, yyjson_mut_doc* doc);
static bool write_layers(const wb_sprite_t* sprite, int parent, yyjson_mut_doc* doc, yyjson_mut_val* list);
static bool write_vertices(const wb_sprite_t* sprite, const wb_layer_t* layer, yyjson_mut_doc* doc,
                           yyjson_mut_val* list);
static bool write_layout(wb_layout_t layout, yyjson_mut_doc* doc, yyjson_mut_val* object);
static bool write_point(wb_point_t point, yyjson_mut_doc* doc, yyjson_mut_val* object);
static bool write_animations(const wb_sprite_t* sprite, int layer, yyjson_mut_doc* doc, yyjson_mut_val* list);
static bool write_keyframes(const wb_sprite_t* sprite, const wb_animation_t* animation, yyjson_mut_doc* doc,
                            yyjson_mut_val* list);
static bool has_animations(const wb_sprite_t* sprite, int layer);
static bool has_children(const wb_sprite_t* sprite, int layer);

// ---- Load ----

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

  // Load into a temporary sprite, so that a failed load leaves the current one alone. It is
  // never drawn, so it needs no mesh.
  wb_sprite_t loaded = {0};
  bool worked = read_sprite(&loaded, yyjson_doc_get_root(doc));
  if (worked) wb_sprite_swap(self, &loaded);
  // Free what the swap replaced, or whatever was read before it failed.
  wb_sprite_free_contents(&loaded);
  free(memory);
  return worked ? self : NULL;
}

// ---- Save ----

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

// ---- Read each part. These return false if the file is invalid or memory runs out ----

static bool read_sprite(wb_sprite_t* sprite, yyjson_val* object)
{
  yyjson_val* layers = yyjson_obj_get(object, "layers");
  if (!yyjson_is_arr(layers)) return false;
  if (!yyjson_is_num(yyjson_obj_get(object, "scale"))) return false;
  wb_sprite_set_scale(sprite, get_float(object, "scale"));

  wb_sprite_counts_t counts = {0};
  count_layers(layers, &counts);
  if (!wb_sprite_reserve(sprite, counts)) return false;

  size_t i, count;
  yyjson_val* layer;
  yyjson_arr_foreach(layers, i, count, layer)
  {
    if (!read_layer(sprite, layer, WB_NO_LAYER)) return false;
  }
  // A corner can follow any layer, so they all have to be there first.
  yyjson_arr_foreach(layers, i, count, layer)
  {
    if (!read_follows(sprite, layer)) return false;
  }
  return true;
}

// Adds what is in these layers and everything below them. yyjson already knows how long each
// list is, so this does not look at any keyframes.
static void count_layers(yyjson_val* layers, wb_sprite_counts_t* counts)
{
  counts->layers += yyjson_arr_size(layers);
  size_t i, layer_count;
  yyjson_val* layer;
  yyjson_arr_foreach(layers, i, layer_count, layer)
  {
    yyjson_val* animations = yyjson_obj_get(layer, "animations");
    counts->animations += yyjson_arr_size(animations);
    size_t j, animation_count;
    yyjson_val* animation;
    yyjson_arr_foreach(animations, j, animation_count, animation)
    {
      counts->keyframes += yyjson_arr_size(yyjson_obj_get(animation, "keyframes"));
    }
    count_layers(yyjson_obj_get(layer, "children"), counts);
  }
}

// Reads a layer and everything below it. That puts parents first in the sprite's list.
static bool read_layer(wb_sprite_t* sprite, yyjson_val* object, int parent)
{
  // Every file in the old format has these. Ignoring them would lose its animations.
  if (yyjson_obj_get(object, "animation_controller") != NULL) return false;

  int index = wb_layers_count(wb_sprite_get_layers(sprite));
  wb_layer_t* layer = wb_sprite_new_layer(sprite, get_string(object, "name"), parent);
  if (layer == NULL) return false;
  wb_layer_set_render_order(layer, get_int(object, "render_order"));
  wb_layer_set_hidden(layer, get_int(object, "hidden") != 0);
  if (!read_vertices(layer, yyjson_obj_get(object, "vertices"))) return false;
  wb_layer_set_layout(layer, read_layout(yyjson_obj_get(object, "layout")));

  size_t i, count;
  yyjson_val *animation, *child;
  yyjson_arr_foreach(yyjson_obj_get(object, "animations"), i, count, animation)
  {
    if (!read_animation(sprite, animation, index)) return false;
  }
  yyjson_arr_foreach(yyjson_obj_get(object, "children"), i, count, child)
  {
    if (!read_layer(sprite, child, index)) return false;
  }
  return true;
}

static bool read_vertices(wb_layer_t* layer, yyjson_val* list)
{
  size_t i, count;
  yyjson_val* vertex;
  yyjson_arr_foreach(list, i, count, vertex)
  {
    if (i >= 4) break;
    // Files used to have only x and y. Guessing the rest would draw the wrong picture.
    if (yyjson_obj_get(vertex, "u") == NULL || yyjson_obj_get(vertex, "v") == NULL) return false;
    wb_layer_set_vertex(layer, i, get_float(vertex, "x"), get_float(vertex, "y"));
    wb_layer_set_uv(layer, i, get_float(vertex, "u"), get_float(vertex, "v"));
  }
  return true;
}

static wb_layout_t read_layout(yyjson_val* object)
{
  return (wb_layout_t){.pivot = read_point(yyjson_obj_get(object, "pivot")),
                       .position = read_point(yyjson_obj_get(object, "position")),
                       .rotation = get_float(object, "rotation")};
}

static wb_point_t read_point(yyjson_val* object)
{
  return wb_point(get_float(object, "x"), get_float(object, "y"));
}

static bool read_animation(wb_sprite_t* sprite, yyjson_val* object, int layer)
{
  wb_animation_t* animation = wb_sprite_new_animation(sprite, get_string(object, "name"), layer);
  if (animation == NULL) return false;
  wb_animation_set_length(animation, get_float(object, "length"));
  wb_animation_set_looping(animation, get_int(object, "doLoop") != 0);

  size_t i, count;
  yyjson_val* keyframe;
  yyjson_arr_foreach(yyjson_obj_get(object, "keyframes"), i, count, keyframe)
  {
    if (!wb_sprite_new_keyframe(sprite, animation, read_keyframe(keyframe))) return false;
  }
  return true;
}

static wb_keyframe_t read_keyframe(yyjson_val* object)
{
  return (wb_keyframe_t){.type = get_int(object, "type"),
                         .time = get_float(object, "time"),
                         .x = get_float(object, "x"),
                         .y = get_float(object, "y"),
                         .z = get_float(object, "z"),
                         .ease_in = get_int(object, "easeIn"),
                         .ease_out = get_int(object, "easeOut")};
}

// Reads which bones the corners follow, for a layer and everything below it.
static bool read_follows(wb_sprite_t* sprite, yyjson_val* object)
{
  const wb_layers_t* layers = wb_sprite_get_layers(sprite);
  wb_layer_t* layer = wb_sprite_get_layer(sprite, get_string(object, "name"));
  size_t i, count;
  yyjson_val *vertex, *child;
  yyjson_arr_foreach(yyjson_obj_get(object, "vertices"), i, count, vertex)
  {
    if (i >= 4) break;
    if (yyjson_obj_get(vertex, "follows") == NULL) continue;
    int other = wb_layers_find(layers, get_string(vertex, "follows"));
    if (other == WB_NO_LAYER) return false;
    wb_layer_follow(layer, i, other, get_int(vertex, "halfway") != 0);
  }
  yyjson_arr_foreach(yyjson_obj_get(object, "children"), i, count, child)
  {
    if (!read_follows(sprite, child)) return false;
  }
  return true;
}

// Returns NULL if it is missing or is not a string.
static const char* get_string(yyjson_val* object, const char* key)
{
  return yyjson_get_str(yyjson_obj_get(object, key));
}

// yyjson_get_real returns zero for a number written without a decimal point.
static float get_float(yyjson_val* object, const char* key)
{
  return (float)yyjson_get_num(yyjson_obj_get(object, key));
}

static int get_int(yyjson_val* object, const char* key)
{
  return yyjson_get_int(yyjson_obj_get(object, key));
}

// ---- Write each part. These return false if the document runs out of memory ----
//
// The document borrows the names of layers and animations instead of copying them.

static bool write_sprite(const wb_sprite_t* sprite, yyjson_mut_doc* doc)
{
  yyjson_mut_val* object = yyjson_mut_obj(doc);
  yyjson_mut_doc_set_root(doc, object);
  if (!yyjson_mut_obj_add_float(doc, object, "scale", wb_sprite_get_scale(sprite))) return false;
  return write_layers(sprite, WB_NO_LAYER, doc, yyjson_mut_obj_add_arr(doc, object, "layers"));
}

// Writes the layers with this parent, and everything below them.
static bool write_layers(const wb_sprite_t* sprite, int parent, yyjson_mut_doc* doc, yyjson_mut_val* list)
{
  if (list == NULL) return false;
  const wb_layers_t* layers = wb_sprite_get_layers(sprite);
  for (int i = 0; i < wb_layers_count(layers); i++)
  {
    const wb_layer_t* layer = wb_layers_at(layers, i);
    if (wb_layer_get_parent(layer) != parent) continue;

    yyjson_mut_val* object = yyjson_mut_arr_add_obj(doc, list);
    if (object == NULL) return false;
    if (!yyjson_mut_obj_add_str(doc, object, "name", wb_layer_get_name(layer))) return false;
    if (wb_layer_is_hidden(layer) && !yyjson_mut_obj_add_int(doc, object, "hidden", 1)) return false;
    if (!yyjson_mut_obj_add_int(doc, object, "render_order", wb_layer_get_render_order(layer))) return false;
    if (!write_vertices(sprite, layer, doc, yyjson_mut_obj_add_arr(doc, object, "vertices"))) return false;
    if (!write_layout(wb_layer_get_layout(layer), doc, yyjson_mut_obj_add_obj(doc, object, "layout")))
      return false;
    if (has_animations(sprite, i))
    {
      if (!write_animations(sprite, i, doc, yyjson_mut_obj_add_arr(doc, object, "animations"))) return false;
    }
    if (has_children(sprite, i))
    {
      if (!write_layers(sprite, i, doc, yyjson_mut_obj_add_arr(doc, object, "children"))) return false;
    }
  }
  return true;
}

static bool write_vertices(const wb_sprite_t* sprite, const wb_layer_t* layer, yyjson_mut_doc* doc,
                           yyjson_mut_val* list)
{
  if (list == NULL) return false;
  for (int i = 0; i < 4; i++)
  {
    const wb_corner_t corner = wb_layer_get_corner(layer, i);
    yyjson_mut_val* object = yyjson_mut_arr_add_obj(doc, list);
    if (object == NULL) return false;
    if (!yyjson_mut_obj_add_float(doc, object, "x", corner.position.x)) return false;
    if (!yyjson_mut_obj_add_float(doc, object, "y", corner.position.y)) return false;
    if (!yyjson_mut_obj_add_float(doc, object, "u", corner.uv.u)) return false;
    if (!yyjson_mut_obj_add_float(doc, object, "v", corner.uv.v)) return false;
    if (corner.follows == WB_NO_LAYER) continue;
    const wb_layer_t* other = wb_layers_at(wb_sprite_get_layers(sprite), corner.follows);
    if (!yyjson_mut_obj_add_str(doc, object, "follows", wb_layer_get_name(other))) return false;
    if (corner.halfway && !yyjson_mut_obj_add_int(doc, object, "halfway", 1)) return false;
  }
  return true;
}

static bool write_layout(wb_layout_t layout, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  if (object == NULL) return false;
  if (!write_point(layout.pivot, doc, yyjson_mut_obj_add_obj(doc, object, "pivot"))) return false;
  if (!write_point(layout.position, doc, yyjson_mut_obj_add_obj(doc, object, "position"))) return false;
  return yyjson_mut_obj_add_float(doc, object, "rotation", layout.rotation);
}

static bool write_point(wb_point_t point, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  if (object == NULL) return false;
  if (!yyjson_mut_obj_add_float(doc, object, "x", point.x)) return false;
  return yyjson_mut_obj_add_float(doc, object, "y", point.y);
}

static bool write_animations(const wb_sprite_t* sprite, int layer, yyjson_mut_doc* doc, yyjson_mut_val* list)
{
  if (list == NULL) return false;
  const wb_animations_t* animations = wb_sprite_get_animations(sprite);
  for (int i = 0; i < wb_animations_count(animations); i++)
  {
    const wb_animation_t* animation = wb_animations_at(animations, i);
    if (wb_animation_get_layer(animation) != layer) continue;

    yyjson_mut_val* object = yyjson_mut_arr_add_obj(doc, list);
    if (object == NULL) return false;
    if (!yyjson_mut_obj_add_str(doc, object, "name", wb_animation_get_name(animation))) return false;
    if (!yyjson_mut_obj_add_float(doc, object, "length", wb_animation_get_length(animation))) return false;
    if (!yyjson_mut_obj_add_int(doc, object, "doLoop", wb_animation_is_looping(animation))) return false;
    if (wb_animation_keyframes_end(animation) == wb_animation_first_keyframe(animation)) continue;
    if (!write_keyframes(sprite, animation, doc, yyjson_mut_obj_add_arr(doc, object, "keyframes")))
      return false;
  }
  return true;
}

static bool write_keyframes(const wb_sprite_t* sprite, const wb_animation_t* animation, yyjson_mut_doc* doc,
                            yyjson_mut_val* list)
{
  if (list == NULL) return false;
  int first = wb_animation_first_keyframe(animation), end = wb_animation_keyframes_end(animation);
  for (int i = first; i < end; i++)
  {
    const wb_keyframe_t* keyframe = wb_keyframes_at(wb_sprite_get_keyframes(sprite), i);
    yyjson_mut_val* object = yyjson_mut_arr_add_obj(doc, list);
    if (object == NULL) return false;
    if (!yyjson_mut_obj_add_float(doc, object, "x", keyframe->x)) return false;
    if (!yyjson_mut_obj_add_float(doc, object, "y", keyframe->y)) return false;
    if (!yyjson_mut_obj_add_float(doc, object, "z", keyframe->z)) return false;
    if (!yyjson_mut_obj_add_float(doc, object, "time", keyframe->time)) return false;
    if (!yyjson_mut_obj_add_int(doc, object, "easeIn", keyframe->ease_in)) return false;
    if (!yyjson_mut_obj_add_int(doc, object, "easeOut", keyframe->ease_out)) return false;
    if (!yyjson_mut_obj_add_int(doc, object, "type", keyframe->type)) return false;
  }
  return true;
}

static bool has_animations(const wb_sprite_t* sprite, int layer)
{
  const wb_animations_t* animations = wb_sprite_get_animations(sprite);
  for (int i = 0; i < wb_animations_count(animations); i++)
  {
    if (wb_animation_get_layer(wb_animations_at(animations, i)) == layer) return true;
  }
  return false;
}

static bool has_children(const wb_sprite_t* sprite, int layer)
{
  for (int i = 0; i < wb_sprite_layer_count(sprite); i++)
  {
    if (wb_layer_get_parent(wb_sprite_layer_at(sprite, i)) == layer) return true;
  }
  return false;
}
