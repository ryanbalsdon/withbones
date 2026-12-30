// How sprites are loaded and saved
//
// wb_sprite_load builds a sprite from JSON text, and wb_sprite_save writes one as JSON
// text. This is the only file that knows what is in that text:
//
//   {"image": {"file", "size": [width, height], "frame": [width, height]},
//    "scale",
//    "layers": [
//      {"name", "z", "hidden",
//       "cut": [left, top, right, bottom],
//       "shape": [left, top, right, bottom],
//       "follows": {"upper left", and the other corners},
//       "halfway": {"upper left", and the other corners},
//       "pivot": [x, y], "translation": [x, y], "rotation", "alpha",
//       "children": [more layers]}],
//    "animations": [
//      {"name", "length", "looping",
//       "layers": {
//         "the name of a layer": [
//           {"time", "translation": [x, y], "rotation", "pivot": [x, y], "scale": [x, y],
//            "alpha", "z", "easing"}]}}]}
//
// The cut is where a layer is in the image, and the shape is where it is drawn before anything
// moves it. They are the same if there is no shape. Without a cut a layer has no picture, and is
// only a bone that moves its children. Either can be four corners instead of a box: lower left,
// lower right, upper left and upper right.
//
// The frame is the area that is meant to be seen. It is measured from the upper left of the image, like
// everything else, and nothing here uses it.
//
// The pivot, translation and rotation of a layer are its layout, and those of a keyframe are
// added to it. An "alpha" goes from 0, for invisible, to 1. That of a keyframe replaces the layer's own,
// and a layer with neither has its parent's. "follows" and "halfway" hold the names of the layers that
// corners move with.
//
// A "z" is a whole number, and layers with a higher one are drawn over the others. It is added to the
// parent's, and a keyframe's is added to that.
//
// A keyframe's "easing" is how everything in it goes to the next one. The names are in easing_names, and it
// is "ease_in_out_sine" if it is missing.
//
// The "size" of the image, the "name" of anything, the "length" and "layers" of an animation, and the "time"
// of a keyframe have to be there. Scales are 1 if they are missing, and other numbers are 0.
//
// Anything else is an error, because ignoring a misspelled key would draw the wrong picture.
// wb_sprite_get_load_error says what is wrong and where. The function that finds a problem
// describes it, and each one that called it adds the part it was reading to the front.
//
// Places in the file are pixels of an image with that size, measured right and down from its upper
// left. The library measures up, and in widths of the image, so the image can be swapped for a larger
// or smaller copy. "Pixels" below has the functions that change
// one into the other.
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

typedef enum { NUMBER, WHOLE_NUMBER, TWO_NUMBERS, YES_OR_NO, TEXT, LIST, OBJECT } kind_t;

typedef struct {
  const char* key;
  kind_t kind;
  bool is_required;
} field_t;

enum { SPRITE_IMAGE, SPRITE_SCALE, SPRITE_LAYERS, SPRITE_ANIMATIONS, SPRITE_FIELDS };
static const field_t sprite_fields[] = {
    [SPRITE_IMAGE] = {"image", OBJECT, true},
    [SPRITE_SCALE] = {"scale", NUMBER},
    [SPRITE_LAYERS] = {"layers", LIST, true},
    [SPRITE_ANIMATIONS] = {"animations", LIST},
};

enum { IMAGE_FILE, IMAGE_SIZE, IMAGE_FRAME, IMAGE_FIELDS };
static const field_t image_fields[] = {
    [IMAGE_FILE] = {"file", TEXT},
    [IMAGE_SIZE] = {"size", TWO_NUMBERS, true},
    [IMAGE_FRAME] = {"frame", TWO_NUMBERS},
};

enum {
  LAYER_NAME,
  LAYER_Z,
  LAYER_HIDDEN,
  LAYER_CUT,
  LAYER_SHAPE,
  LAYER_FOLLOWS,
  LAYER_HALFWAY,
  LAYER_PIVOT,
  LAYER_TRANSLATION,
  LAYER_ROTATION,
  LAYER_ALPHA,
  LAYER_CHILDREN,
  LAYER_FIELDS
};
static const field_t layer_fields[] = {
    [LAYER_NAME] = {"name", TEXT, true},
    [LAYER_Z] = {"z", WHOLE_NUMBER},
    [LAYER_HIDDEN] = {"hidden", YES_OR_NO},
    [LAYER_CUT] = {"cut", LIST},
    [LAYER_SHAPE] = {"shape", LIST},
    [LAYER_FOLLOWS] = {"follows", OBJECT},
    [LAYER_HALFWAY] = {"halfway", OBJECT},
    [LAYER_PIVOT] = {"pivot", TWO_NUMBERS},
    [LAYER_TRANSLATION] = {"translation", TWO_NUMBERS},
    [LAYER_ROTATION] = {"rotation", NUMBER},
    [LAYER_ALPHA] = {"alpha", NUMBER},
    [LAYER_CHILDREN] = {"children", LIST},
};

// In the same order as the library's corners.
enum { CORNERS = 4 };
static const field_t corner_fields[CORNERS] = {
    {"lower left", TEXT}, {"lower right", TEXT}, {"upper left", TEXT}, {"upper right", TEXT}};

enum { ANIMATION_NAME, ANIMATION_LENGTH, ANIMATION_LOOPING, ANIMATION_LAYERS, ANIMATION_FIELDS };
static const field_t animation_fields[] = {
    [ANIMATION_NAME] = {"name", TEXT, true},
    [ANIMATION_LENGTH] = {"length", NUMBER, true},
    [ANIMATION_LOOPING] = {"looping", YES_OR_NO},
    [ANIMATION_LAYERS] = {"layers", OBJECT, true},
};

// Each kind of movement is a keyframe of its own in the library.
enum {
  KEYFRAME_TIME,
  KEYFRAME_TRANSLATION,
  KEYFRAME_ROTATION,
  KEYFRAME_PIVOT,
  KEYFRAME_SCALE,
  KEYFRAME_ALPHA,
  KEYFRAME_Z,
  KEYFRAME_EASING,
  KEYFRAME_FIELDS
};
static const field_t keyframe_fields[] = {
    [KEYFRAME_TIME] = {"time", NUMBER, true},   [KEYFRAME_TRANSLATION] = {"translation", TWO_NUMBERS},
    [KEYFRAME_ROTATION] = {"rotation", NUMBER}, [KEYFRAME_PIVOT] = {"pivot", TWO_NUMBERS},
    [KEYFRAME_SCALE] = {"scale", TWO_NUMBERS},  [KEYFRAME_ALPHA] = {"alpha", NUMBER},
    [KEYFRAME_Z] = {"z", WHOLE_NUMBER},         [KEYFRAME_EASING] = {"easing", TEXT},
};
static const int movement_fields[WB_KEYFRAME_TYPE_COUNT] = {
    [WB_KEYFRAME_TYPE_TRANSLATION] = KEYFRAME_TRANSLATION,
    [WB_KEYFRAME_TYPE_ROTATION] = KEYFRAME_ROTATION,
    [WB_KEYFRAME_TYPE_PIVOT] = KEYFRAME_PIVOT,
    [WB_KEYFRAME_TYPE_SCALE] = KEYFRAME_SCALE,
    [WB_KEYFRAME_TYPE_ALPHA] = KEYFRAME_ALPHA,
    [WB_KEYFRAME_TYPE_Z] = KEYFRAME_Z,
};

static const char* const easing_names[WB_EASING_COUNT] = {
    [WB_EASING_IN_OUT_SINE] = "ease_in_out_sine",
    [WB_EASING_IN_SINE] = "ease_in_sine",
    [WB_EASING_OUT_SINE] = "ease_out_sine",
    [WB_EASING_LINEAR] = "linear",
    [WB_EASING_HOLD] = "hold",
};

static bool read_sprite(wb_sprite_t* sprite, yyjson_val* object);
static bool read_image(wb_sprite_t* sprite, yyjson_val* object);
static int count_layers(yyjson_val* layers);
static void count_animations(yyjson_val* animations, wb_sprite_counts_t* counts);
static bool read_layers(wb_sprite_t* sprite, yyjson_val* list, int parent);
static bool read_layer(wb_sprite_t* sprite, yyjson_val* object, int parent);
static bool read_corners(wb_sprite_t* sprite, wb_layer_t* layer, yyjson_val* cut, yyjson_val* shape);
static bool read_box(wb_sprite_t* sprite, yyjson_val* list, const char* key, wb_point_t corners[CORNERS]);
static bool read_all_follows(wb_sprite_t* sprite, yyjson_val* layers);
static bool read_follows(wb_sprite_t* sprite, yyjson_val* layer);
static bool read_animations(wb_sprite_t* sprite, yyjson_val* list);
static bool read_animation(wb_sprite_t* sprite, yyjson_val* object);
static bool read_keyframes(wb_sprite_t* sprite, wb_animation_t* animation, yyjson_val* list);
static bool read_keyframe(wb_sprite_t* sprite, wb_animation_t* animation, yyjson_val* object,
                          float latest[WB_KEYFRAME_TYPE_COUNT]);
static bool has_keyframe(const wb_sprite_t* sprite, const wb_animation_t* animation, int type, float time);

static bool find_values(wb_sprite_t* sprite, yyjson_val* object, const field_t* fields, int field_count,
                        yyjson_val** values);
static int find_field(const field_t* fields, int field_count, const char* key);
static int find_easing(yyjson_val* name);
static float get_float(yyjson_val* number);
static wb_point_t get_point(yyjson_val* pair);
static bool is_yes(yyjson_val* value);
static bool has_name(yyjson_val* object);
static const char* get_name(yyjson_val* object);
static bool check_name(wb_sprite_t* sprite, const char* name);
static bool check_alpha(wb_sprite_t* sprite, yyjson_val* alpha);
static bool is_kind(yyjson_val* value, kind_t kind);
static bool are_numbers(yyjson_val* list, size_t count);
static bool is_whole(double number);
static const char* describe_kind(kind_t kind);
static const char* describe_value(yyjson_val* value);
static bool fail(wb_sprite_t* sprite, const char* format, ...) __attribute__((format(printf, 2, 3)));
static bool fail_inside(wb_sprite_t* sprite, const char* format, ...) __attribute__((format(printf, 2, 3)));
static bool fail_inside_layer(wb_sprite_t* sprite, yyjson_val* layer, int parent, size_t index);
static bool fail_inside_animation(wb_sprite_t* sprite, yyjson_val* animation, size_t index);
static bool fail_unknown_key(wb_sprite_t* sprite, const char* key, const field_t* fields, int field_count);
static bool fail_syntax(wb_sprite_t* sprite, const char* text, size_t length, yyjson_read_err error);

static wb_point_t from_pixels(wb_point_t pixels, wb_size_t image);
static wb_point_t to_pixels(wb_point_t place, wb_size_t image);
static wb_point_t distance_from_pixels(wb_point_t pixels, wb_size_t image);
static wb_point_t distance_to_pixels(wb_point_t distance, wb_size_t image);
static float round_pixels(double pixels, wb_size_t image);

static bool write_sprite(wb_sprite_t* sprite, yyjson_mut_doc* doc);
static bool write_layers(const wb_sprite_t* sprite, int parent, yyjson_mut_doc* doc, yyjson_mut_val* list);
static bool write_corners(const wb_sprite_t* sprite, const wb_layer_t* layer, yyjson_mut_doc* doc,
                          yyjson_mut_val* object);
static bool write_box(const char* key, const wb_point_t corners[CORNERS], yyjson_mut_doc* doc,
                      yyjson_mut_val* object);
static bool write_follows(const wb_sprite_t* sprite, const wb_layer_t* layer, bool halfway,
                          yyjson_mut_doc* doc, yyjson_mut_val* object);
static bool write_layout(wb_layout_t layout, wb_size_t image, yyjson_mut_doc* doc, yyjson_mut_val* object);
static bool write_animations(wb_sprite_t* sprite, yyjson_mut_doc* doc, yyjson_mut_val* list);
static bool write_keyframes(const wb_sprite_t* sprite, const wb_animation_t* animation, yyjson_mut_doc* doc,
                            yyjson_mut_val* list);
static bool write_movement(const wb_keyframe_t* keyframe, wb_size_t image, yyjson_mut_doc* doc,
                           yyjson_mut_val* object);
static bool write_point(const char* key, wb_point_t point, yyjson_mut_doc* doc, yyjson_mut_val* object);
static bool write_number(const char* key, float number, yyjson_mut_doc* doc, yyjson_mut_val* object);
static yyjson_mut_val* make_number(float number, yyjson_mut_doc* doc);
static bool is_replaced(const wb_keyframes_t* keyframes, int index, int end);
static bool are_together(const wb_keyframe_t* a, const wb_keyframe_t* b);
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
  // Every key and value takes at least two bytes of output, such as "0,", so a
  // document that outgrows this block would not fit the buffer either.
  size_t values = size / 2 + 1;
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
  if (!read_image(sprite, values[SPRITE_IMAGE])) return fail_inside(sprite, "image");
  wb_sprite_set_scale(sprite, values[SPRITE_SCALE] != NULL ? get_float(values[SPRITE_SCALE]) : 1);

  yyjson_val *layers = values[SPRITE_LAYERS], *animations = values[SPRITE_ANIMATIONS];
  wb_sprite_counts_t counts = {.layers = count_layers(layers)};
  count_animations(animations, &counts);
  if (!wb_sprite_reserve(sprite, counts)) return false;

  // Corners and animations name layers from anywhere in the tree, so those come first.
  if (!read_layers(sprite, layers, WB_NO_LAYER)) return false;
  if (!read_all_follows(sprite, layers)) return false;
  return read_animations(sprite, animations);
}

static bool read_image(wb_sprite_t* sprite, yyjson_val* object)
{
  yyjson_val* values[IMAGE_FIELDS];
  if (!find_values(sprite, object, image_fields, IMAGE_FIELDS, values)) return false;
  const char* file = yyjson_get_str(values[IMAGE_FILE]);
  if (file != NULL && file[0] == '\0') return fail(sprite, "its \"file\" is empty");
  if (!wb_sprite_set_image_file(sprite, file))
    return fail(sprite, "its \"file\" is %zu bytes long, but the most is %d", strlen(file),
                WB_IMAGE_FILE_SIZE - 1);
  const wb_point_t size = get_point(values[IMAGE_SIZE]);
  if (size.x <= 0 || size.y <= 0) return fail(sprite, "its \"size\" should be a width and height above 0");
  wb_sprite_set_image_size(sprite, wb_size(size.x, size.y));
  if (values[IMAGE_FRAME] == NULL) return true;
  const wb_point_t frame = get_point(values[IMAGE_FRAME]);
  if (frame.x <= 0 || frame.y <= 0) return fail(sprite, "its \"frame\" should be a width and height above 0");
  wb_sprite_set_frame_size(sprite, wb_size(frame.x, frame.y));
  return true;
}

// Counts these layers and everything below them.
static int count_layers(yyjson_val* layers)
{
  int total = yyjson_arr_size(layers);
  size_t i, count;
  yyjson_val* layer;
  yyjson_arr_foreach(layers, i, count, layer)
  {
    total += count_layers(yyjson_obj_get(layer, "children"));
  }
  return total;
}

// The library has one animation for each layer that moves, and one keyframe for each movement.
static void count_animations(yyjson_val* animations, wb_sprite_counts_t* counts)
{
  size_t i, j, k, animation_count, layer_count, moment_count;
  yyjson_val *animation, *name, *moments, *moment;
  yyjson_arr_foreach(animations, i, animation_count, animation)
  {
    yyjson_val* layers = yyjson_obj_get(animation, "layers");
    if (!yyjson_is_obj(layers)) continue; // read_animation says what is wrong
    counts->animations += yyjson_obj_size(layers);
    yyjson_obj_foreach(layers, j, layer_count, name, moments)
    {
      yyjson_arr_foreach(moments, k, moment_count, moment)
      {
        // Everything in it is a movement, apart from these.
        counts->keyframes += yyjson_obj_size(moment);
        if (yyjson_obj_get(moment, "time") != NULL) counts->keyframes--;
        if (yyjson_obj_get(moment, "easing") != NULL) counts->keyframes--;
      }
    }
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
  if (wb_layers_find(wb_sprite_get_layers(sprite), name) != WB_NO_LAYER)
    return fail(sprite, "another layer has the same name");

  wb_layer_t* layer = wb_sprite_new_layer(sprite, name, parent);
  if (layer == NULL) return false;
  wb_layer_set_z(layer, (int)yyjson_get_num(values[LAYER_Z]));
  wb_layer_set_hidden(layer, is_yes(values[LAYER_HIDDEN]));
  if (!check_alpha(sprite, values[LAYER_ALPHA])) return false;
  if (values[LAYER_ALPHA] != NULL) wb_layer_set_alpha(layer, get_float(values[LAYER_ALPHA]));

  const wb_size_t image = wb_sprite_get_image_size(sprite);
  wb_layer_set_layout(layer,
                      (wb_layout_t){
                          .pivot = from_pixels(get_point(values[LAYER_PIVOT]), image),
                          .position = distance_from_pixels(get_point(values[LAYER_TRANSLATION]), image),
                          .rotation = get_float(values[LAYER_ROTATION]),
                      });

  if (values[LAYER_CUT] != NULL) return read_corners(sprite, layer, values[LAYER_CUT], values[LAYER_SHAPE]);
  const int need_a_cut[] = {LAYER_SHAPE, LAYER_FOLLOWS, LAYER_HALFWAY};
  for (int i = 0; i < 3; i++)
  {
    if (values[need_a_cut[i]] != NULL)
      return fail(sprite, "it has a \"%s\" but no \"cut\"", layer_fields[need_a_cut[i]].key);
  }
  return true;
}

static bool read_corners(wb_sprite_t* sprite, wb_layer_t* layer, yyjson_val* cut, yyjson_val* shape)
{
  wb_point_t cut_corners[CORNERS], shape_corners[CORNERS];
  if (!read_box(sprite, cut, "cut", cut_corners)) return false;
  memcpy(shape_corners, cut_corners, sizeof(shape_corners));
  if (shape != NULL && !read_box(sprite, shape, "shape", shape_corners)) return false;

  const wb_size_t image = wb_sprite_get_image_size(sprite);
  for (int i = 0; i < CORNERS; i++)
  {
    const wb_point_t place = from_pixels(shape_corners[i], image);
    wb_layer_set_vertex(layer, i, place.x, place.y);
    wb_layer_set_uv(layer, i, cut_corners[i].x / image.width, 1 - cut_corners[i].y / image.height);
  }
  return true;
}

// Fills in the corners of a box, or of any other shape with four. They are still in pixels.
static bool read_box(wb_sprite_t* sprite, yyjson_val* list, const char* key, wb_point_t corners[CORNERS])
{
  if (are_numbers(list, 4))
  {
    const wb_point_t upper_left = {get_float(yyjson_arr_get(list, 0)), get_float(yyjson_arr_get(list, 1))};
    const wb_point_t lower_right = {get_float(yyjson_arr_get(list, 2)), get_float(yyjson_arr_get(list, 3))};
    corners[0] = wb_point(upper_left.x, lower_right.y);
    corners[1] = lower_right;
    corners[2] = upper_left;
    corners[3] = wb_point(lower_right.x, upper_left.y);
    return true;
  }

  bool are_corners = yyjson_arr_size(list) == CORNERS;
  for (int i = 0; i < CORNERS; i++)
  {
    yyjson_val* corner = yyjson_arr_get(list, i);
    if (!are_numbers(corner, 2)) are_corners = false;
    if (are_corners) corners[i] = get_point(corner);
  }
  if (are_corners) return true;
  return fail(
      sprite,
      "\"%s\" should be 4 numbers, for its left, top, right and bottom, or 4 corners such as [10, 20]", key);
}

// Reads which bones the corners follow, for these layers and everything below them.
static bool read_all_follows(wb_sprite_t* sprite, yyjson_val* layers)
{
  size_t i, count;
  yyjson_val* layer;
  yyjson_arr_foreach(layers, i, count, layer)
  {
    if (!read_follows(sprite, layer)) return fail_inside_layer(sprite, layer, WB_NO_LAYER, i);
    if (!read_all_follows(sprite, yyjson_obj_get(layer, "children"))) return false;
  }
  return true;
}

static bool read_follows(wb_sprite_t* sprite, yyjson_val* layer)
{
  const char* keys[] = {"follows", "halfway"};
  yyjson_val* corners[2][CORNERS] = {0};
  for (int i = 0; i < 2; i++)
  {
    yyjson_val* object = yyjson_obj_get(layer, keys[i]);
    if (object != NULL && !find_values(sprite, object, corner_fields, CORNERS, corners[i]))
      return fail_inside(sprite, "%s", keys[i]);
  }

  for (int corner = 0; corner < CORNERS; corner++)
  {
    const char* place = corner_fields[corner].key;
    if (corners[0][corner] != NULL && corners[1][corner] != NULL)
      return fail(sprite, "\"%s\" is in both \"follows\" and \"halfway\"", place);
    for (int i = 0; i < 2; i++)
    {
      const char* other = yyjson_get_str(corners[i][corner]);
      if (other != NULL && !wb_sprite_follow(sprite, get_name(layer), corner, other, i == 1))
        return fail(sprite, "%s: \"%s\" is \"%.60s\", but no layer has that name", keys[i], place, other);
    }
  }
  return true;
}

static bool read_animations(wb_sprite_t* sprite, yyjson_val* list)
{
  size_t i, count;
  yyjson_val* animation;
  yyjson_arr_foreach(list, i, count, animation)
  {
    if (!read_animation(sprite, animation)) return fail_inside_animation(sprite, animation, i);
  }
  return true;
}

static bool read_animation(wb_sprite_t* sprite, yyjson_val* object)
{
  yyjson_val* values[ANIMATION_FIELDS];
  if (!find_values(sprite, object, animation_fields, ANIMATION_FIELDS, values)) return false;
  const char* name = yyjson_get_str(values[ANIMATION_NAME]);
  if (!check_name(sprite, name)) return false;
  if (wb_sprite_get_animation_length(sprite, name) > 0)
    return fail(sprite, "another animation has the same name");
  float length = get_float(values[ANIMATION_LENGTH]);
  if (length <= 0) return fail(sprite, "its \"length\" should be above 0");
  if (yyjson_obj_size(values[ANIMATION_LAYERS]) == 0) return fail(sprite, "its \"layers\" has none in it");

  size_t i, count;
  yyjson_val *key, *keyframes;
  yyjson_obj_foreach(values[ANIMATION_LAYERS], i, count, key, keyframes)
  {
    const char* layer_name = yyjson_get_str(key);
    int layer = wb_layers_find(wb_sprite_get_layers(sprite), layer_name);
    if (layer == WB_NO_LAYER)
      return fail(sprite, "it moves \"%.60s\", but no layer has that name", layer_name);
    if (wb_animations_find(wb_sprite_get_animations(sprite), name, layer) != NULL)
      return fail(sprite, "layer \"%s\" is in it twice", layer_name);
    wb_animation_t* animation = wb_sprite_new_animation(sprite, name, layer);
    if (animation == NULL) return false;
    wb_animation_set_length(animation, length);
    wb_animation_set_looping(animation, is_yes(values[ANIMATION_LOOPING]));
    if (!read_keyframes(sprite, animation, keyframes)) return fail_inside(sprite, "layer \"%s\"", layer_name);
  }
  return true;
}

static bool read_keyframes(wb_sprite_t* sprite, wb_animation_t* animation, yyjson_val* list)
{
  if (!yyjson_is_arr(list))
    return fail(sprite, "its keyframes should be a list, not %s", describe_value(list));
  // The latest time so far of each kind of movement.
  float latest[WB_KEYFRAME_TYPE_COUNT];
  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
    latest[type] = -INFINITY;
  size_t i, count;
  yyjson_val* keyframe;
  yyjson_arr_foreach(list, i, count, keyframe)
  {
    if (!read_keyframe(sprite, animation, keyframe, latest)) return fail_inside(sprite, "keyframes[%zu]", i);
  }
  return true;
}

// Adds one of the library's keyframes for each kind of movement.
static bool read_keyframe(wb_sprite_t* sprite, wb_animation_t* animation, yyjson_val* object,
                          float latest[WB_KEYFRAME_TYPE_COUNT])
{
  yyjson_val* values[KEYFRAME_FIELDS];
  if (!find_values(sprite, object, keyframe_fields, KEYFRAME_FIELDS, values)) return false;
  if (!check_alpha(sprite, values[KEYFRAME_ALPHA])) return false;
  int easing = find_easing(values[KEYFRAME_EASING]);
  if (easing == WB_EASING_COUNT)
    return fail(sprite, "\"easing\" should be \"ease_in_out_sine\", \"ease_in_sine\", \"ease_out_sine\", "
                        "\"linear\" or \"hold\"");
  const wb_size_t image = wb_sprite_get_image_size(sprite);
  bool moves = false;
  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
  {
    yyjson_val* value = values[movement_fields[type]];
    if (value == NULL) continue;
    moves = true;
    wb_keyframe_t keyframe = {.type = type, .time = get_float(values[KEYFRAME_TIME]), .easing = easing};
    // Files usually have them in order, and then there is no need to search.
    if (keyframe.time <= latest[type] && has_keyframe(sprite, animation, type, keyframe.time))
      return fail(sprite, "another keyframe has a \"%s\" at the same time",
                  keyframe_fields[movement_fields[type]].key);
    latest[type] = fmaxf(latest[type], keyframe.time);

    wb_point_t point = get_point(value);
    if (type == WB_KEYFRAME_TYPE_TRANSLATION || type == WB_KEYFRAME_TYPE_PIVOT)
      point = distance_from_pixels(point, image);
    keyframe.x = point.x;
    keyframe.y = point.y;
    if (type == WB_KEYFRAME_TYPE_ALPHA) keyframe.x = get_float(value);
    if (type == WB_KEYFRAME_TYPE_ROTATION || type == WB_KEYFRAME_TYPE_Z) keyframe.z = get_float(value);
    if (!wb_sprite_new_keyframe(sprite, animation, keyframe)) return false;
  }
  if (moves) return true;
  return fail(sprite, "it needs a \"translation\", \"rotation\", \"pivot\", \"scale\", \"alpha\" or \"z\"");
}

static bool has_keyframe(const wb_sprite_t* sprite, const wb_animation_t* animation, int type, float time)
{
  const wb_keyframes_t* keyframes = wb_sprite_get_keyframes(sprite);
  for (int i = wb_animation_first_keyframe(animation); i < wb_animation_keyframes_end(animation); i++)
  {
    const wb_keyframe_t* keyframe = wb_keyframes_at(keyframes, i);
    if (keyframe->time == time && keyframe->type == type) return true;
  }
  return false;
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

// Returns WB_EASING_COUNT if there is no easing with this name.
static int find_easing(yyjson_val* name)
{
  if (name == NULL) return WB_EASING_IN_OUT_SINE;
  int easing = 0;
  while (easing < WB_EASING_COUNT && strcmp(easing_names[easing], yyjson_get_str(name)) != 0)
    easing++;
  return easing;
}

// Zero if it is missing. yyjson_get_real would also return zero for a number written without
// a decimal point.
static float get_float(yyjson_val* number)
{
  return (float)yyjson_get_num(number);
}

static wb_point_t get_point(yyjson_val* pair)
{
  return wb_point(get_float(yyjson_arr_get(pair, 0)), get_float(yyjson_arr_get(pair, 1)));
}

static bool is_yes(yyjson_val* value)
{
  return yyjson_is_true(value);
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

// It can be missing.
static bool check_alpha(wb_sprite_t* sprite, yyjson_val* alpha)
{
  float number = get_float(alpha);
  return (number >= 0 && number <= 1) || fail(sprite, "\"alpha\" should be from 0 to 1");
}

static bool is_kind(yyjson_val* value, kind_t kind)
{
  switch (kind)
  {
  case NUMBER:
    return yyjson_is_num(value) && isfinite(get_float(value));
  case WHOLE_NUMBER:
    return yyjson_is_num(value) && is_whole(yyjson_get_num(value));
  case TWO_NUMBERS:
    return are_numbers(value, 2);
  case YES_OR_NO:
    return yyjson_is_bool(value);
  case TEXT:
    return yyjson_is_str(value);
  case LIST:
    return yyjson_is_arr(value);
  case OBJECT:
    return yyjson_is_obj(value);
  }
  return false;
}

// Whether it is a list of this many numbers.
static bool are_numbers(yyjson_val* list, size_t count)
{
  if (!yyjson_is_arr(list) || yyjson_arr_size(list) != count) return false;
  size_t i, size;
  yyjson_val* number;
  yyjson_arr_foreach(list, i, size, number)
  {
    if (!is_kind(number, NUMBER)) return false;
  }
  return true;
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
  case TWO_NUMBERS:
    return "a list of 2 numbers";
  case YES_OR_NO:
    return "true or false";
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
  if (yyjson_is_bool(value)) return yyjson_is_true(value) ? "true" : "false";
  if (yyjson_is_str(value)) return "text";
  if (yyjson_is_arr(value)) return "this list";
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
  char known[160] = "";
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

// ---- Pixels ----
//
// Saved pixels are rounded, to a two-millionth of the image's width or less. That is too little to see,
// and keeps a number that was typed as 40 from coming back as 39.999998.

static wb_point_t from_pixels(wb_point_t pixels, wb_size_t image)
{
  return wb_point(pixels.x / (double)image.width, ((double)image.height - pixels.y) / image.width);
}

static wb_point_t to_pixels(wb_point_t place, wb_size_t image)
{
  return wb_point(round_pixels((double)place.x * image.width, image),
                  round_pixels(image.height - (double)place.y * image.width, image));
}

static wb_point_t distance_from_pixels(wb_point_t pixels, wb_size_t image)
{
  return wb_point(pixels.x / image.width, -pixels.y / image.width);
}

static wb_point_t distance_to_pixels(wb_point_t distance, wb_size_t image)
{
  return wb_point(round_pixels((double)distance.x * image.width, image),
                  round_pixels((double)-distance.y * image.width, image));
}

static float round_pixels(double pixels, wb_size_t image)
{
  // Three decimal places for 1000 pixels, four for 100, and so on.
  double steps = pow(10, fmax(6 - floor(log10(image.width)), 0));
  return round(pixels * steps) / steps;
}

// ---- Write each part. These return false if the document runs out of memory ----
//
// The document borrows names and the path of the image instead of copying them.

static bool write_sprite(wb_sprite_t* sprite, yyjson_mut_doc* doc)
{
  yyjson_mut_val* object = yyjson_mut_obj(doc);
  yyjson_mut_doc_set_root(doc, object);
  const wb_size_t image = wb_sprite_get_image_size(sprite);
  yyjson_mut_val* image_object = yyjson_mut_obj_add_obj(doc, object, "image");
  const char* file = wb_sprite_get_image_file(sprite);
  if (file != NULL && !yyjson_mut_obj_add_str(doc, image_object, "file", file)) return false;
  if (!write_point("size", wb_point(image.width, image.height), doc, image_object)) return false;
  const wb_size_t frame = wb_sprite_get_frame_size(sprite);
  if (frame.width > 0 && !write_point("frame", wb_point(frame.width, frame.height), doc, image_object))
    return false;
  float scale = wb_sprite_get_scale(sprite);
  if (scale != 1 && !write_number("scale", scale, doc, object)) return false;
  if (!write_layers(sprite, WB_NO_LAYER, doc, yyjson_mut_obj_add_arr(doc, object, "layers"))) return false;
  if (wb_sprite_animation_count(sprite) == 0) return true;
  return write_animations(sprite, doc, yyjson_mut_obj_add_arr(doc, object, "animations"));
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
    int z = wb_layer_get_z(layer);
    if (z != 0 && !yyjson_mut_obj_add_int(doc, object, "z", z)) return false;
    if (wb_layer_is_hidden(layer) && !yyjson_mut_obj_add_bool(doc, object, "hidden", true)) return false;
    if (wb_layer_has_picture(layer) && !write_corners(sprite, layer, doc, object)) return false;
    if (!write_layout(wb_layer_get_layout(layer), wb_sprite_get_image_size(sprite), doc, object))
      return false;
    float alpha = wb_layer_get_alpha(layer);
    if (alpha >= 0 && !write_number("alpha", alpha, doc, object)) return false;
    if (has_children(sprite, i))
    {
      if (!write_layers(sprite, i, doc, yyjson_mut_obj_add_arr(doc, object, "children"))) return false;
    }
  }
  return true;
}

static bool write_corners(const wb_sprite_t* sprite, const wb_layer_t* layer, yyjson_mut_doc* doc,
                          yyjson_mut_val* object)
{
  const wb_size_t image = wb_sprite_get_image_size(sprite);
  wb_point_t cut[CORNERS], shape[CORNERS];
  bool is_same = true;
  for (int i = 0; i < CORNERS; i++)
  {
    const wb_corner_t corner = wb_layer_get_corner(layer, i);
    cut[i] = wb_point(round_pixels((double)corner.uv.u * image.width, image),
                      round_pixels((1 - (double)corner.uv.v) * image.height, image));
    shape[i] = to_pixels(wb_point(corner.position.x, corner.position.y), image);
    if (cut[i].x != shape[i].x || cut[i].y != shape[i].y) is_same = false;
  }
  if (!write_box("cut", cut, doc, object)) return false;
  if (!is_same && !write_box("shape", shape, doc, object)) return false;
  if (!write_follows(sprite, layer, false, doc, object)) return false;
  return write_follows(sprite, layer, true, doc, object);
}

static bool write_box(const char* key, const wb_point_t corners[CORNERS], yyjson_mut_doc* doc,
                      yyjson_mut_val* object)
{
  yyjson_mut_val* list = yyjson_mut_obj_add_arr(doc, object, key);
  const wb_point_t lower_left = corners[0], lower_right = corners[1], upper_left = corners[2];
  bool is_box = lower_left.x == upper_left.x && lower_left.y == lower_right.y &&
                corners[3].x == lower_right.x && corners[3].y == upper_left.y;
  if (is_box)
  {
    const float sides[] = {upper_left.x, upper_left.y, lower_right.x, lower_right.y};
    for (int i = 0; i < 4; i++)
    {
      if (!yyjson_mut_arr_append(list, make_number(sides[i], doc))) return false;
    }
    return true;
  }
  for (int i = 0; i < CORNERS; i++)
  {
    yyjson_mut_val* corner = yyjson_mut_arr_add_arr(doc, list);
    if (!yyjson_mut_arr_append(corner, make_number(corners[i].x, doc))) return false;
    if (!yyjson_mut_arr_append(corner, make_number(corners[i].y, doc))) return false;
  }
  return true;
}

// Writes the corners that go halfway, or the ones that follow another layer fully.
static bool write_follows(const wb_sprite_t* sprite, const wb_layer_t* layer, bool halfway,
                          yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  yyjson_mut_val* names = NULL;
  for (int i = 0; i < CORNERS; i++)
  {
    const wb_corner_t corner = wb_layer_get_corner(layer, i);
    if (corner.follows == WB_NO_LAYER || corner.halfway != halfway) continue;
    if (names == NULL) names = yyjson_mut_obj_add_obj(doc, object, halfway ? "halfway" : "follows");
    const wb_layer_t* other = wb_layers_at(wb_sprite_get_layers(sprite), corner.follows);
    if (!yyjson_mut_obj_add_str(doc, names, corner_fields[i].key, wb_layer_get_name(other))) return false;
  }
  return true;
}

static bool write_layout(wb_layout_t layout, wb_size_t image, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  if (!write_point("pivot", to_pixels(layout.pivot, image), doc, object)) return false;
  const wb_point_t translation = distance_to_pixels(layout.position, image);
  if (translation.x != 0 || translation.y != 0)
  {
    if (!write_point("translation", translation, doc, object)) return false;
  }
  return layout.rotation == 0 || write_number("rotation", layout.rotation, doc, object);
}

// The library has one animation for each layer. The ones that share a name are one here.
static bool write_animations(wb_sprite_t* sprite, yyjson_mut_doc* doc, yyjson_mut_val* list)
{
  if (list == NULL) return false;
  const wb_animations_t* animations = wb_sprite_get_animations(sprite);
  for (int i = 0; i < wb_sprite_animation_count(sprite); i++)
  {
    const char* name = wb_sprite_animation_name(sprite, i);
    yyjson_mut_val* object = yyjson_mut_arr_add_obj(doc, list);
    if (!yyjson_mut_obj_add_str(doc, object, "name", name)) return false;
    if (!write_number("length", wb_sprite_get_animation_length(sprite, name), doc, object)) return false;
    bool looping = wb_sprite_is_animation_looping(sprite, name);
    if (looping && !yyjson_mut_obj_add_bool(doc, object, "looping", true)) return false;

    yyjson_mut_val* layers = yyjson_mut_obj_add_obj(doc, object, "layers");
    for (int j = 0; j < wb_animations_count(animations); j++)
    {
      const wb_animation_t* animation = wb_animations_at(animations, j);
      if (!wb_animation_is_named(animation, name)) continue;
      const wb_layer_t* layer = wb_layers_at(wb_sprite_get_layers(sprite), wb_animation_get_layer(animation));
      yyjson_mut_val* keyframes = yyjson_mut_obj_add_arr(doc, layers, wb_layer_get_name(layer));
      if (!write_keyframes(sprite, animation, doc, keyframes)) return false;
    }
  }
  return true;
}

// Movements that have the same time and easing are written together.
static bool write_keyframes(const wb_sprite_t* sprite, const wb_animation_t* animation, yyjson_mut_doc* doc,
                            yyjson_mut_val* list)
{
  if (list == NULL) return false;
  const wb_keyframes_t* keyframes = wb_sprite_get_keyframes(sprite);
  int first = wb_animation_first_keyframe(animation), end = wb_animation_keyframes_end(animation);
  for (int i = first; i < end; i++)
  {
    const wb_keyframe_t* keyframe = wb_keyframes_at(keyframes, i);
    bool is_written = is_replaced(keyframes, i, end);
    for (int j = first; j < i && !is_written; j++)
      is_written = are_together(wb_keyframes_at(keyframes, j), keyframe) && !is_replaced(keyframes, j, end);
    if (is_written) continue;

    yyjson_mut_val* object = yyjson_mut_arr_add_obj(doc, list);
    if (!write_number("time", keyframe->time, doc, object)) return false;
    for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
    {
      for (int j = i; j < end; j++)
      {
        const wb_keyframe_t* other = wb_keyframes_at(keyframes, j);
        if (other->type != type || !are_together(keyframe, other) || is_replaced(keyframes, j, end)) continue;
        if (!write_movement(other, wb_sprite_get_image_size(sprite), doc, object)) return false;
      }
    }
    if (keyframe->easing == WB_EASING_IN_OUT_SINE) continue;
    if (!yyjson_mut_obj_add_str(doc, object, "easing", easing_names[keyframe->easing])) return false;
  }
  return true;
}

static bool write_movement(const wb_keyframe_t* keyframe, wb_size_t image, yyjson_mut_doc* doc,
                           yyjson_mut_val* object)
{
  const char* key = keyframe_fields[movement_fields[keyframe->type]].key;
  if (keyframe->type == WB_KEYFRAME_TYPE_ROTATION) return write_number(key, keyframe->z, doc, object);
  if (keyframe->type == WB_KEYFRAME_TYPE_ALPHA) return write_number(key, keyframe->x, doc, object);
  if (keyframe->type == WB_KEYFRAME_TYPE_Z) return write_number(key, roundf(keyframe->z), doc, object);
  const wb_point_t point = {keyframe->x, keyframe->y};
  bool is_distance = keyframe->type != WB_KEYFRAME_TYPE_SCALE;
  return write_point(key, is_distance ? distance_to_pixels(point, image) : point, doc, object);
}

static bool write_point(const char* key, wb_point_t point, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  yyjson_mut_val* list = yyjson_mut_obj_add_arr(doc, object, key);
  if (!yyjson_mut_arr_append(list, make_number(point.x, doc))) return false;
  return yyjson_mut_arr_append(list, make_number(point.y, doc));
}

static bool write_number(const char* key, float number, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  return yyjson_mut_obj_add_val(doc, object, key, make_number(number, doc));
}

// Whole numbers are written without a decimal point.
static yyjson_mut_val* make_number(float number, yyjson_mut_doc* doc)
{
  return is_whole(number) ? yyjson_mut_int(doc, (int)number) : yyjson_mut_float(doc, number);
}

// Only the last of several keyframes for one movement at one time makes a difference.
static bool is_replaced(const wb_keyframes_t* keyframes, int index, int end)
{
  const wb_keyframe_t* keyframe = wb_keyframes_at(keyframes, index);
  for (int i = index + 1; i < end; i++)
  {
    const wb_keyframe_t* later = wb_keyframes_at(keyframes, i);
    if (later->time == keyframe->time && later->type == keyframe->type) return true;
  }
  return false;
}

static bool are_together(const wb_keyframe_t* a, const wb_keyframe_t* b)
{
  return a->time == b->time && a->easing == b->easing;
}

static bool has_children(const wb_sprite_t* sprite, int layer)
{
  for (int i = 0; i < wb_sprite_layer_count(sprite); i++)
  {
    if (wb_layer_get_parent(wb_sprite_layer_at(sprite, i)) == layer) return true;
  }
  return false;
}
