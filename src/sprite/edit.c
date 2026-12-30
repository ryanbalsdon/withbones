// How a sprite is edited
//
// Most of this finds one thing and reads or changes it. The hard part is that layers know
// each other by their place in the sprite's list, so changing the list means correcting
// every place. rearrange does that for all the functions that need it: it builds a new list
// from the old one, in whatever order it is given, and drops the layers that are left out.

#include <withbones/edit.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "sprite.h"

static bool rearrange(wb_sprite_t* self, const int* old_places, int count);
static int list_tree(const wb_sprite_t* self, int parent, int without, int* places);
static bool is_below(const wb_sprite_t* self, int place, int ancestor);
static bool is_usable_name(const char* name);
static void remove_animation_at(wb_sprite_t* self, int index);
static int first_index_of(const wb_sprite_t* self, const char* name);

// ---- The image ----

bool wb_sprite_set_image_file(wb_sprite_t* self, const char* path)
{
  if (path == NULL) path = "";
  size_t length = strlen(path);
  if (length >= WB_IMAGE_FILE_SIZE) return false;
  memmove(self->image_file, path, length + 1);
  return true;
}

void wb_sprite_set_image_size(wb_sprite_t* self, wb_size_t size)
{
  if (size.width > 0 && size.height > 0) self->image_size = size;
}

bool wb_sprite_set_frame_size(wb_sprite_t* self, wb_size_t size)
{
  const bool is_none = size.width == 0 && size.height == 0;
  const bool is_size = size.width > 0 && size.height > 0 && isfinite(size.width) && isfinite(size.height);
  if (!is_none && !is_size) return false;
  self->frame_size = size;
  return true;
}

// ---- Layers ----

int wb_sprite_layer_count(const wb_sprite_t* self)
{
  return wb_layers_count(&self->layers);
}

wb_layer_t* wb_sprite_layer_at(const wb_sprite_t* self, int place)
{
  return wb_layers_at(&self->layers, place);
}

int wb_sprite_find_layer(const wb_sprite_t* self, const char* name)
{
  return wb_layers_find(&self->layers, name);
}

void wb_sprite_get_outline(const wb_sprite_t* self, int place, wb_point_t corners[4])
{
  wb_vertex_t placed[4];
  wb_layer_get_placed_corners(wb_layers_at(&self->layers, place), &self->layers, placed);
  for (int i = 0; i < 4; i++)
    corners[i] = wb_point(placed[i].x, placed[i].y);
}

bool wb_sprite_rename_layer(wb_sprite_t* self, int place, const char* name)
{
  if (!is_usable_name(name)) return false;
  int same = wb_layers_find(&self->layers, name);
  if (same != WB_NO_LAYER && same != place) return false;
  return wb_layer_set_name(wb_layers_at(&self->layers, place), name);
}

bool wb_sprite_move_layer(wb_sprite_t* self, int place, int parent)
{
  if (parent != WB_NO_LAYER && is_below(self, parent, place)) return false;
  wb_layer_t* layer = wb_layers_at(&self->layers, place);
  int old_parent = wb_layer_get_parent(layer);
  wb_layer_set_parent(layer, parent);
  if (wb_sprite_sort_layers(self)) return true;
  wb_layer_set_parent(layer, old_parent);
  return false;
}

bool wb_sprite_remove_layer(wb_sprite_t* self, int place)
{
  int* places = malloc(wb_layers_count(&self->layers) * sizeof(int));
  if (places == NULL) return false;
  int count = list_tree(self, WB_NO_LAYER, place, places);
  bool worked = rearrange(self, places, count);
  free(places);
  return worked;
}

bool wb_sprite_sort_layers(wb_sprite_t* self)
{
  if (wb_layers_count(&self->layers) == 0) return true;
  int* places = malloc(wb_layers_count(&self->layers) * sizeof(int));
  if (places == NULL) return false;
  int count = list_tree(self, WB_NO_LAYER, WB_NO_LAYER, places);
  bool worked = rearrange(self, places, count);
  free(places);
  return worked;
}

// ---- Animations ----

int wb_sprite_animation_count(const wb_sprite_t* self)
{
  int count = 0;
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    if (first_index_of(self, wb_animation_get_name(wb_animations_at(&self->animations, i))) == i) count++;
  }
  return count;
}

const char* wb_sprite_animation_name(const wb_sprite_t* self, int index)
{
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    const char* name = wb_animation_get_name(wb_animations_at(&self->animations, i));
    if (first_index_of(self, name) != i) continue;
    if (index-- == 0) return name;
  }
  return NULL;
}

bool wb_sprite_has_animation(const wb_sprite_t* self, const char* name, int layer)
{
  return wb_animations_find(&self->animations, name, layer) != NULL;
}

bool wb_sprite_rename_animation(wb_sprite_t* self, const char* name, const char* new_name)
{
  if (!is_usable_name(new_name)) return false;
  if (first_index_of(self, new_name) >= 0) return false;
  // The name could be borrowed from one of the animations this is about to change.
  char old_name[WB_NAME_SIZE];
  if (!wb_copy_name(old_name, name)) return false;
  bool found = false;
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = wb_animations_at(&self->animations, i);
    if (!wb_animation_is_named(animation, old_name)) continue;
    wb_animation_set_name(animation, new_name);
    found = true;
  }
  return found;
}

void wb_sprite_remove_animation(wb_sprite_t* self, const char* name)
{
  char old_name[WB_NAME_SIZE];
  if (!wb_copy_name(old_name, name)) return;
  for (int i = wb_animations_count(&self->animations) - 1; i >= 0; i--)
  {
    if (wb_animation_is_named(wb_animations_at(&self->animations, i), old_name)) remove_animation_at(self, i);
  }
}

bool wb_sprite_is_animation_looping(const wb_sprite_t* self, const char* name)
{
  int index = first_index_of(self, name);
  if (index < 0) return false;
  return wb_animation_is_looping(wb_animations_at(&self->animations, index));
}

// ---- Keyframes ----

int wb_sprite_keyframe_count(const wb_sprite_t* self, const char* animation, int layer)
{
  const wb_animation_t* found = wb_animations_find(&self->animations, animation, layer);
  if (found == NULL) return 0;
  return wb_animation_keyframes_end(found) - wb_animation_first_keyframe(found);
}

const wb_keyframe_t* wb_sprite_list_keyframes(const wb_sprite_t* self, const char* animation, int layer,
                                              int* count)
{
  *count = 0;
  const wb_animation_t* found = wb_animations_find(&self->animations, animation, layer);
  if (found == NULL) return NULL;
  int first = wb_animation_first_keyframe(found);
  *count = wb_animation_keyframes_end(found) - first;
  return *count > 0 ? wb_keyframes_at(&self->keyframes, first) : NULL;
}

wb_keyframe_t wb_sprite_get_keyframe(const wb_sprite_t* self, const char* animation, int layer, int index)
{
  const wb_animation_t* found = wb_animations_find(&self->animations, animation, layer);
  return wb_keyframes_get(&self->keyframes, wb_animation_first_keyframe(found) + index);
}

int wb_sprite_set_keyframe(wb_sprite_t* self, const char* animation, int layer, int index,
                           wb_keyframe_t keyframe)
{
  const wb_animation_t* found = wb_animations_find(&self->animations, animation, layer);
  const int first = wb_animation_first_keyframe(found), end = wb_animation_keyframes_end(found);
  wb_keyframe_t* keyframes = wb_keyframes_at(&self->keyframes, 0);
  int place = first + index;
  const float old_time = keyframes[place].time;
  // Go past those between its old time and its new one, and end up after any at the new one.
  while (keyframe.time > old_time && place + 1 < end && keyframes[place + 1].time <= keyframe.time)
  {
    keyframes[place] = keyframes[place + 1];
    place++;
  }
  while (keyframe.time < old_time && place > first && keyframes[place - 1].time > keyframe.time)
  {
    keyframes[place] = keyframes[place - 1];
    place--;
  }
  keyframes[place] = keyframe;
  return place - first;
}

void wb_sprite_remove_keyframe(wb_sprite_t* self, const char* animation, int layer, int index)
{
  wb_animation_t* found = wb_animations_find(&self->animations, animation, layer);
  wb_keyframes_remove(&self->keyframes, wb_animation_first_keyframe(found) + index);
  wb_animation_shrink_keyframes(found);
  for (int i = wb_animations_count(&self->animations) - 1; i >= 0; i--)
  {
    wb_animation_t* later = wb_animations_at(&self->animations, i);
    if (later == found) break;
    wb_animation_shift_keyframes(later, -1);
  }
}

wb_vertex_t wb_sprite_sample_animation(const wb_sprite_t* self, const char* animation, int layer,
                                       wb_keyframe_type_t type, float time)
{
  const wb_animation_t* found = wb_animations_find(&self->animations, animation, layer);
  if (found == NULL) return wb_layer_no_movement(type);
  wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(found, &self->keyframes, time, movements);
  return movements[type];
}

// ---- Helpers for changing the list of layers ----

// Makes the list hold only the layers from these places, in this order. Parents have to be
// listed before their children.
static bool rearrange(wb_sprite_t* self, const int* old_places, int count)
{
  int old_count = wb_layers_count(&self->layers);
  int* new_places = malloc(old_count * sizeof(int));
  wb_layers_t layers = {0};
  if (new_places == NULL || !wb_layers_reserve(&layers, count))
  {
    free(new_places);
    return false;
  }
  for (int i = 0; i < old_count; i++)
    new_places[i] = WB_NO_LAYER;
  for (int i = 0; i < count; i++)
    new_places[old_places[i]] = i;

  for (int i = 0; i < count; i++)
  {
    wb_layers_add(&layers, wb_layers_get(&self->layers, old_places[i]));
    wb_layer_correct_places(wb_layers_at(&layers, i), new_places);
  }
  for (int i = wb_animations_count(&self->animations) - 1; i >= 0; i--)
  {
    wb_animation_t* animation = wb_animations_at(&self->animations, i);
    int layer = new_places[wb_animation_get_layer(animation)];
    if (layer == WB_NO_LAYER) remove_animation_at(self, i);
    if (layer != WB_NO_LAYER) wb_animation_set_layer(animation, layer);
  }
  wb_layers_free(&self->layers);
  self->layers = layers;
  free(new_places);
  return true;
}

// Lists the places of the layers with this parent, each followed by everything below it.
// Leaves out one layer and what is below that. Returns how many it listed.
static int list_tree(const wb_sprite_t* self, int parent, int without, int* places)
{
  int count = 0;
  for (int i = 0; i < wb_layers_count(&self->layers); i++)
  {
    if (i == without || wb_layer_get_parent(wb_layers_at(&self->layers, i)) != parent) continue;
    places[count++] = i;
    count += list_tree(self, i, without, places + count);
  }
  return count;
}

// A layer counts as below itself.
static bool is_below(const wb_sprite_t* self, int place, int ancestor)
{
  while (place != WB_NO_LAYER && place != ancestor)
    place = wb_layer_get_parent(wb_layers_at(&self->layers, place));
  return place == ancestor;
}

static bool is_usable_name(const char* name)
{
  return name != NULL && name[0] != '\0';
}

// ---- Helpers for animations ----

static void remove_animation_at(wb_sprite_t* self, int index)
{
  const wb_animation_t* animation = wb_animations_at(&self->animations, index);
  int first = wb_animation_first_keyframe(animation);
  int count = wb_animation_keyframes_end(animation) - first;
  for (int i = 0; i < count; i++)
    wb_keyframes_remove(&self->keyframes, first);
  wb_animations_remove(&self->animations, index);
  for (int i = index; i < wb_animations_count(&self->animations); i++)
    wb_animation_shift_keyframes(wb_animations_at(&self->animations, i), -count);
}

// Returns -1 if no layer has the animation.
static int first_index_of(const wb_sprite_t* self, const char* name)
{
  for (int i = 0; i < wb_animations_count(&self->animations); i++)
  {
    if (wb_animation_is_named(wb_animations_at(&self->animations, i), name)) return i;
  }
  return -1;
}
