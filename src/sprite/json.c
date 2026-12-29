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
// it moves from there. There are four vertices, one for each corner. A layer with none has no
// picture, and is only a bone that moves its children. "x" and "y" are a corner's place in the
// layer's shape. "u" and "v" are its place in the image, from 0 at the lower left to 1.
// "follows" is the name of another layer.
//
// Every vertex needs its "u" and "v", and a keyframe that scales needs its "x" and "y". Other
// numbers count as zero if they are missing. Lists with nothing in them are left out, apart from
// the first "layers".
//
// Anything else is an error, because ignoring a misspelled key would draw the wrong picture.
// wb_sprite_get_load_error says what is wrong and where. The function that finds a problem
// describes it, and each one that called it adds the part it was reading to the front.
//
// The functions that read and write each part are in the same order as the text.

#include "json.h"
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sprite.h"

// ---- What each part can hold ----

typedef enum { NUMBER, WHOLE_NUMBER, YES_OR_NO, TEXT, LIST, OBJECT } kind_t;

typedef struct {
  const char* key;
  kind_t kind;
  bool is_required;
} field_t;

enum { SPRITE_SCALE, SPRITE_LAYERS, SPRITE_FIELDS };
static const field_t sprite_fields[] = {
    [SPRITE_SCALE] = {"scale", NUMBER, true},
    [SPRITE_LAYERS] = {"layers", LIST, true},
};

enum {
  LAYER_NAME,
  LAYER_HIDDEN,
  LAYER_RENDER_ORDER,
  LAYER_VERTICES,
  LAYER_LAYOUT,
  LAYER_ANIMATIONS,
  LAYER_CHILDREN,
  LAYER_FIELDS
};
static const field_t layer_fields[] = {
    [LAYER_NAME] = {"name", TEXT, true},
    [LAYER_HIDDEN] = {"hidden", YES_OR_NO},
    [LAYER_RENDER_ORDER] = {"render_order", WHOLE_NUMBER},
    [LAYER_VERTICES] = {"vertices", LIST},
    [LAYER_LAYOUT] = {"layout", OBJECT},
    [LAYER_ANIMATIONS] = {"animations", LIST},
    [LAYER_CHILDREN] = {"children", LIST},
};

enum { VERTEX_X, VERTEX_Y, VERTEX_U, VERTEX_V, VERTEX_FOLLOWS, VERTEX_HALFWAY, VERTEX_FIELDS };
static const field_t vertex_fields[] = {
    [VERTEX_X] = {"x", NUMBER},           [VERTEX_Y] = {"y", NUMBER},
    [VERTEX_U] = {"u", NUMBER, true},     [VERTEX_V] = {"v", NUMBER, true},
    [VERTEX_FOLLOWS] = {"follows", TEXT}, [VERTEX_HALFWAY] = {"halfway", YES_OR_NO},
};

enum { LAYOUT_PIVOT, LAYOUT_POSITION, LAYOUT_ROTATION, LAYOUT_FIELDS };
static const field_t layout_fields[] = {
    [LAYOUT_PIVOT] = {"pivot", OBJECT},
    [LAYOUT_POSITION] = {"position", OBJECT},
    [LAYOUT_ROTATION] = {"rotation", NUMBER},
};

enum { POINT_X, POINT_Y, POINT_FIELDS };
static const field_t point_fields[] = {
    [POINT_X] = {"x", NUMBER},
    [POINT_Y] = {"y", NUMBER},
};

enum { ANIMATION_NAME, ANIMATION_LENGTH, ANIMATION_LOOPS, ANIMATION_KEYFRAMES, ANIMATION_FIELDS };
static const field_t animation_fields[] = {
    [ANIMATION_NAME] = {"name", TEXT, true},
    [ANIMATION_LENGTH] = {"length", NUMBER},
    [ANIMATION_LOOPS] = {"doLoop", YES_OR_NO},
    [ANIMATION_KEYFRAMES] = {"keyframes", LIST},
};

enum {
  KEYFRAME_X,
  KEYFRAME_Y,
  KEYFRAME_Z,
  KEYFRAME_TIME,
  KEYFRAME_EASE_IN,
  KEYFRAME_EASE_OUT,
  KEYFRAME_TYPE,
  KEYFRAME_FIELDS
};
static const field_t keyframe_fields[] = {
    [KEYFRAME_X] = {"x", NUMBER},
    [KEYFRAME_Y] = {"y", NUMBER},
    [KEYFRAME_Z] = {"z", NUMBER},
    [KEYFRAME_TIME] = {"time", NUMBER},
    [KEYFRAME_EASE_IN] = {"easeIn", YES_OR_NO},
    [KEYFRAME_EASE_OUT] = {"easeOut", YES_OR_NO},
    [KEYFRAME_TYPE] = {"type", WHOLE_NUMBER},
};

static bool read_sprite(wb_sprite_t* sprite, yyjson_val* object);
static void count_layers(yyjson_val* layers, wb_sprite_counts_t* counts);
static bool read_layers(wb_sprite_t* sprite, yyjson_val* list, int parent);
static bool read_layer(wb_sprite_t* sprite, yyjson_val* object, int parent);
static bool read_vertices(wb_sprite_t* sprite, wb_layer_t* layer, yyjson_val* list);
static bool read_layout(wb_sprite_t* sprite, wb_layer_t* layer, yyjson_val* object);
static bool read_point(wb_sprite_t* sprite, yyjson_val* object, wb_point_t* point);
static bool read_animation(wb_sprite_t* sprite, yyjson_val* object, int layer);
static bool read_keyframe(wb_sprite_t* sprite, wb_animation_t* animation, yyjson_val* object);
static bool read_follows(wb_sprite_t* sprite, yyjson_val* object);

static bool find_values(wb_sprite_t* sprite, yyjson_val* object, const field_t* fields, int field_count,
                        yyjson_val** values);
static int find_field(const field_t* fields, int field_count, const char* key);
static float get_float(yyjson_val* number);
static bool is_yes(yyjson_val* value);
static bool has_name(yyjson_val* object);
static const char* get_name(yyjson_val* object);
static bool check_name(wb_sprite_t* sprite, const char* name);
static bool is_kind(yyjson_val* value, kind_t kind);
static bool is_whole(double number);
static const char* describe_kind(kind_t kind);
static const char* describe_value(yyjson_val* value);
static bool fail(wb_sprite_t* sprite, const char* format, ...) __attribute__((format(printf, 2, 3)));
static bool fail_inside(wb_sprite_t* sprite, const char* format, ...) __attribute__((format(printf, 2, 3)));
static bool fail_inside_layer(wb_sprite_t* sprite, yyjson_val* layer, int parent, size_t index);
static bool fail_inside_animation(wb_sprite_t* sprite, yyjson_val* animation, size_t index);
static bool fail_unknown_key(wb_sprite_t* sprite, const char* key, const field_t* fields, int field_count);
static bool fail_syntax(wb_sprite_t* sprite, const char* text, size_t length, yyjson_read_err error);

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
  if (self == NULL) return NULL;
  // Every other problem is described where it is found.
  strcpy(self->load_error, text == NULL ? "there is no text" : "not enough memory");
  if (text == NULL) return NULL;
  size_t length = strlen(text);
  size_t size = yyjson_read_max_memory_usage(length, 0);
  void* memory = size ? malloc(size) : NULL;
  if (memory == NULL) return NULL;
  yyjson_alc pool;
  yyjson_alc_pool_init(&pool, memory, size);
  // yyjson leaves the text alone unless asked to parse in place.
  yyjson_read_err error;
  yyjson_doc* doc = yyjson_read_opts((char*)text, length, 0, &pool, &error);

  // Load into a temporary sprite, so that a failed load leaves the current one alone. It is
  // never drawn, so it needs no mesh.
  wb_sprite_t loaded = {0};
  bool worked = doc != NULL ? read_sprite(&loaded, yyjson_doc_get_root(doc))
                            : fail_syntax(&loaded, text, length, error);
  if (worked) wb_sprite_swap(self, &loaded);
  if (!worked && loaded.load_error[0] != '\0') strcpy(self->load_error, loaded.load_error);
  // Free what the swap replaced, or whatever was read before it failed.
  wb_sprite_free_contents(&loaded);
  free(memory);
  return worked ? self : NULL;
}

const char* wb_sprite_get_load_error(const wb_sprite_t* self)
{
  return self->load_error;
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
  yyjson_val* values[SPRITE_FIELDS];
  if (!find_values(sprite, object, sprite_fields, SPRITE_FIELDS, values)) return false;
  wb_sprite_set_scale(sprite, get_float(values[SPRITE_SCALE]));

  yyjson_val* layers = values[SPRITE_LAYERS];
  wb_sprite_counts_t counts = {0};
  count_layers(layers, &counts);
  if (!wb_sprite_reserve(sprite, counts)) return false;
  if (!read_layers(sprite, layers, WB_NO_LAYER)) return false;

  // A corner can follow any layer, so they all have to be there first.
  size_t i, count;
  yyjson_val* layer;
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

static bool read_layers(wb_sprite_t* sprite, yyjson_val* list, int parent)
{
  size_t i, count;
  yyjson_val* layer;
  yyjson_arr_foreach(list, i, count, layer)
  {
    int index = wb_layers_count(wb_sprite_get_layers(sprite));
    if (!read_layer(sprite, layer, parent)) return fail_inside_layer(sprite, layer, parent, i);
    // Its name is enough to find it, so a problem in a child does not list its parents.
    if (!read_layers(sprite, yyjson_obj_get(layer, "children"), index)) return false;
  }
  return true;
}

// Reads a layer but not its children. They come next, which puts parents first in the
// sprite's list.
static bool read_layer(wb_sprite_t* sprite, yyjson_val* object, int parent)
{
  yyjson_val* values[LAYER_FIELDS];
  if (!find_values(sprite, object, layer_fields, LAYER_FIELDS, values)) return false;
  const char* name = yyjson_get_str(values[LAYER_NAME]);
  if (!check_name(sprite, name)) return false;
  const wb_layers_t* layers = wb_sprite_get_layers(sprite);
  if (wb_layers_find(layers, name) != WB_NO_LAYER) return fail(sprite, "another layer has the same name");

  int index = wb_layers_count(layers);
  wb_layer_t* layer = wb_sprite_new_layer(sprite, name, parent);
  if (layer == NULL) return false;
  wb_layer_set_render_order(layer, (int)yyjson_get_num(values[LAYER_RENDER_ORDER]));
  wb_layer_set_hidden(layer, is_yes(values[LAYER_HIDDEN]));
  if (!read_vertices(sprite, layer, values[LAYER_VERTICES])) return false;
  if (!read_layout(sprite, layer, values[LAYER_LAYOUT])) return false;

  size_t i, count;
  yyjson_val* animation;
  yyjson_arr_foreach(values[LAYER_ANIMATIONS], i, count, animation)
  {
    if (!read_animation(sprite, animation, index)) return fail_inside_animation(sprite, animation, i);
  }
  return true;
}

static bool read_vertices(wb_sprite_t* sprite, wb_layer_t* layer, yyjson_val* list)
{
  size_t i, count;
  yyjson_val *vertex, *values[VERTEX_FIELDS];
  yyjson_arr_foreach(list, i, count, vertex)
  {
    if (count != 4) return fail(sprite, "\"vertices\" has %zu in it, but a layer has 4 corners", count);
    if (!find_values(sprite, vertex, vertex_fields, VERTEX_FIELDS, values))
      return fail_inside(sprite, "vertices[%zu]", i);
    wb_layer_set_vertex(layer, i, get_float(values[VERTEX_X]), get_float(values[VERTEX_Y]));
    wb_layer_set_uv(layer, i, get_float(values[VERTEX_U]), get_float(values[VERTEX_V]));
  }
  return true;
}

static bool read_layout(wb_sprite_t* sprite, wb_layer_t* layer, yyjson_val* object)
{
  if (object == NULL) return true;
  yyjson_val* values[LAYOUT_FIELDS];
  wb_layout_t layout = {.rotation = 0};
  if (!find_values(sprite, object, layout_fields, LAYOUT_FIELDS, values))
    return fail_inside(sprite, "layout");
  if (!read_point(sprite, values[LAYOUT_PIVOT], &layout.pivot)) return fail_inside(sprite, "layout: pivot");
  if (!read_point(sprite, values[LAYOUT_POSITION], &layout.position))
    return fail_inside(sprite, "layout: position");
  layout.rotation = get_float(values[LAYOUT_ROTATION]);
  wb_layer_set_layout(layer, layout);
  return true;
}

static bool read_point(wb_sprite_t* sprite, yyjson_val* object, wb_point_t* point)
{
  if (object == NULL) return true;
  yyjson_val* values[POINT_FIELDS];
  if (!find_values(sprite, object, point_fields, POINT_FIELDS, values)) return false;
  *point = wb_point(get_float(values[POINT_X]), get_float(values[POINT_Y]));
  return true;
}

static bool read_animation(wb_sprite_t* sprite, yyjson_val* object, int layer)
{
  yyjson_val* values[ANIMATION_FIELDS];
  if (!find_values(sprite, object, animation_fields, ANIMATION_FIELDS, values)) return false;
  const char* name = yyjson_get_str(values[ANIMATION_NAME]);
  if (!check_name(sprite, name)) return false;
  if (wb_animations_find(wb_sprite_get_animations(sprite), name, layer) != NULL)
    return fail(sprite, "this layer has another animation with the same name");

  wb_animation_t* animation = wb_sprite_new_animation(sprite, name, layer);
  if (animation == NULL) return false;
  wb_animation_set_length(animation, get_float(values[ANIMATION_LENGTH]));
  wb_animation_set_looping(animation, is_yes(values[ANIMATION_LOOPS]));

  size_t i, count;
  yyjson_val* keyframe;
  yyjson_arr_foreach(values[ANIMATION_KEYFRAMES], i, count, keyframe)
  {
    if (!read_keyframe(sprite, animation, keyframe)) return fail_inside(sprite, "keyframes[%zu]", i);
  }
  return true;
}

static bool read_keyframe(wb_sprite_t* sprite, wb_animation_t* animation, yyjson_val* object)
{
  yyjson_val* values[KEYFRAME_FIELDS];
  if (!find_values(sprite, object, keyframe_fields, KEYFRAME_FIELDS, values)) return false;
  int type = (int)yyjson_get_num(values[KEYFRAME_TYPE]);
  if (type < 0 || type >= WB_KEYFRAME_TYPE_COUNT)
    return fail(sprite,
                "\"type\" is %d, but it can only be 0 to move, 1 to rotate, 2 to move the pivot "
                "or 3 to scale",
                type);
  // Counting a missing one as 0 would make the layer disappear.
  if (type == WB_KEYFRAME_TYPE_SCALE && values[KEYFRAME_X] == NULL)
    return fail(sprite, "a scale needs an \"x\"");
  if (type == WB_KEYFRAME_TYPE_SCALE && values[KEYFRAME_Y] == NULL)
    return fail(sprite, "a scale needs a \"y\"");
  const wb_keyframe_t keyframe = {.type = type,
                                  .time = get_float(values[KEYFRAME_TIME]),
                                  .x = get_float(values[KEYFRAME_X]),
                                  .y = get_float(values[KEYFRAME_Y]),
                                  .z = get_float(values[KEYFRAME_Z]),
                                  .ease_in = is_yes(values[KEYFRAME_EASE_IN]),
                                  .ease_out = is_yes(values[KEYFRAME_EASE_OUT])};
  return wb_sprite_new_keyframe(sprite, animation, keyframe);
}

// Reads which bones the corners follow, for a layer and everything below it.
static bool read_follows(wb_sprite_t* sprite, yyjson_val* object)
{
  const wb_layers_t* layers = wb_sprite_get_layers(sprite);
  const char* name = get_name(object);
  wb_layer_t* layer = wb_sprite_get_layer(sprite, name);
  size_t i, count;
  yyjson_val *vertex, *child;
  yyjson_arr_foreach(yyjson_obj_get(object, "vertices"), i, count, vertex)
  {
    const char* follows = yyjson_get_str(yyjson_obj_get(vertex, "follows"));
    if (follows == NULL) continue;
    int other = wb_layers_find(layers, follows);
    if (other == WB_NO_LAYER)
    {
      fail(sprite, "it follows \"%.60s\", but no layer has that name", follows);
      return fail_inside(sprite, "layer \"%s\": vertices[%zu]", name, i);
    }
    wb_layer_follow(layer, i, other, is_yes(yyjson_obj_get(vertex, "halfway")));
  }
  yyjson_arr_foreach(yyjson_obj_get(object, "children"), i, count, child)
  {
    if (!read_follows(sprite, child)) return false;
  }
  return true;
}

// ---- Find the values in an object, and check them ----

// Puts each field's value in the same place as the field, or NULL if it is missing. Returns
// false if the object has anything that is not a field, or a value of the wrong kind.
static bool find_values(wb_sprite_t* sprite, yyjson_val* object, const field_t* fields, int field_count,
                        yyjson_val** values)
{
  if (!yyjson_is_obj(object)) return fail(sprite, "this should be an object, not %s", describe_value(object));
  for (int i = 0; i < field_count; i++)
    values[i] = NULL;

  // Files usually have the fields in the same order as our list, so try the next one first.
  int next = 0;
  size_t i, count;
  yyjson_val *key, *value;
  yyjson_obj_foreach(object, i, count, key, value)
  {
    const char* text = yyjson_get_str(key);
    int field = next;
    if (field == field_count || strcmp(text, fields[field].key) != 0)
      field = find_field(fields, field_count, text);
    if (field == field_count) return fail_unknown_key(sprite, text, fields, field_count);
    if (!is_kind(value, fields[field].kind))
      return fail(sprite, "\"%s\" should be %s, not %s", text, describe_kind(fields[field].kind),
                  describe_value(value));
    values[field] = value;
    next = field + 1;
  }

  for (int i = 0; i < field_count; i++)
  {
    if (fields[i].is_required && values[i] == NULL) return fail(sprite, "\"%s\" is missing", fields[i].key);
  }
  return true;
}

// Returns the count if there is none.
static int find_field(const field_t* fields, int field_count, const char* key)
{
  int field = 0;
  while (field < field_count && strcmp(fields[field].key, key) != 0)
    field++;
  return field;
}

// Zero if it is missing. yyjson_get_real would also return zero for a number written without
// a decimal point.
static float get_float(yyjson_val* number)
{
  return (float)yyjson_get_num(number);
}

static bool is_yes(yyjson_val* value)
{
  return yyjson_is_true(value) || yyjson_get_num(value) != 0;
}

static bool has_name(yyjson_val* object)
{
  const char* name = get_name(object);
  return name != NULL && name[0] != '\0';
}

// Returns NULL if it is missing or is not text.
static const char* get_name(yyjson_val* object)
{
  return yyjson_get_str(yyjson_obj_get(object, "name"));
}

static bool check_name(wb_sprite_t* sprite, const char* name)
{
  if (name[0] == '\0') return fail(sprite, "its name is empty");
  size_t length = strlen(name);
  if (length < WB_NAME_SIZE) return true;
  return fail(sprite, "its name is %zu bytes long, but the most is %d", length, WB_NAME_SIZE - 1);
}

static bool is_kind(yyjson_val* value, kind_t kind)
{
  switch (kind)
  {
  case NUMBER:
    return yyjson_is_num(value) && isfinite(get_float(value));
  case WHOLE_NUMBER:
    return yyjson_is_num(value) && is_whole(yyjson_get_num(value));
  case YES_OR_NO:
    return yyjson_is_num(value) || yyjson_is_bool(value);
  case TEXT:
    return yyjson_is_str(value);
  case LIST:
    return yyjson_is_arr(value);
  case OBJECT:
    return yyjson_is_obj(value);
  }
  return false;
}

static bool is_whole(double number)
{
  return fabs(number) <= INT_MAX && number == trunc(number);
}

// ---- Describe what is wrong. The ones that start with fail always return false ----

static const char* describe_kind(kind_t kind)
{
  switch (kind)
  {
  case NUMBER:
    return "a number";
  case WHOLE_NUMBER:
    return "a whole number";
  case YES_OR_NO:
    return "0 or 1";
  case TEXT:
    return "text";
  case LIST:
    return "a list";
  case OBJECT:
    return "an object";
  }
  return "";
}

static const char* describe_value(yyjson_val* value)
{
  if (yyjson_is_num(value))
  {
    double number = yyjson_get_num(value);
    if (!isfinite((float)number) || fabs(number) > INT_MAX) return "one this large";
    return is_whole(number) ? "a number" : "a fraction";
  }
  if (yyjson_is_bool(value)) return "true or false";
  if (yyjson_is_str(value)) return "text";
  if (yyjson_is_arr(value)) return "a list";
  if (yyjson_is_obj(value)) return "an object";
  return "null";
}

static bool fail(wb_sprite_t* sprite, const char* format, ...)
{
  va_list values;
  va_start(values, format);
  vsnprintf(sprite->load_error, sizeof(sprite->load_error), format, values);
  va_end(values);
  return false;
}

// Adds where the problem is to the front of its description. Running out of memory has none,
// because it could happen anywhere.
static bool fail_inside(wb_sprite_t* sprite, const char* format, ...)
{
  if (sprite->load_error[0] == '\0') return false;
  char place[sizeof(sprite->load_error)], problem[sizeof(sprite->load_error)];
  va_list values;
  va_start(values, format);
  vsnprintf(place, sizeof(place), format, values);
  va_end(values);
  strcpy(problem, sprite->load_error);
  return fail(sprite, "%s: %s", place, problem);
}

// Its name is enough to find it. Without one, it needs its place in its parent.
static bool fail_inside_layer(wb_sprite_t* sprite, yyjson_val* layer, int parent, size_t index)
{
  if (has_name(layer)) return fail_inside(sprite, "layer \"%.60s\"", get_name(layer));
  if (parent == WB_NO_LAYER) return fail_inside(sprite, "layers[%zu]", index);
  const wb_layer_t* above = wb_layers_at(wb_sprite_get_layers(sprite), parent);
  return fail_inside(sprite, "layer \"%s\": children[%zu]", wb_layer_get_name(above), index);
}

static bool fail_inside_animation(wb_sprite_t* sprite, yyjson_val* animation, size_t index)
{
  if (has_name(animation)) return fail_inside(sprite, "animation \"%.60s\"", get_name(animation));
  return fail_inside(sprite, "animations[%zu]", index);
}

static bool fail_unknown_key(wb_sprite_t* sprite, const char* key, const field_t* fields, int field_count)
{
  char known[128] = "";
  for (int i = 0; i < field_count; i++)
  {
    size_t used = strlen(known);
    snprintf(known + used, sizeof(known) - used, "%s%s", i > 0 ? ", " : "", fields[i].key);
  }
  return fail(sprite, "\"%.60s\" does not belong here. These do: %s", key, known);
}

static bool fail_syntax(wb_sprite_t* sprite, const char* text, size_t length, yyjson_read_err error)
{
  if (error.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) return false;
  size_t line = 1, column = 1, character;
  yyjson_locate_pos(text, length, error.pos, &line, &column, &character);
  return fail(sprite, "line %zu, column %zu: %s", line, column, error.msg);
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
    if (wb_layer_has_picture(layer))
    {
      if (!write_vertices(sprite, layer, doc, yyjson_mut_obj_add_arr(doc, object, "vertices"))) return false;
    }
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
