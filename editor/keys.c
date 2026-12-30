// How keyframes are edited
//
// A keyframe's place is its layer and its index in that layer's list for the animation, and
// those lists are in order of time. So adding, removing or moving one changes the indexes of
// others. add_key, remove_key and set_key are the only functions here that do those, and they
// correct the selection. Everything that removes goes backwards.
//
// keys_set_pose is what most editing comes down to. Dragging in the main area and typing in
// the side panel both call it, and it makes a keyframe when there is none.

#include "keys.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "room.h"

typedef struct {
  key_place_t place;
  float time_before; // it was moved
} selected_t;

typedef struct {
  char layer[WB_NAME_SIZE];
  wb_keyframe_t keyframe;
} copied_t;

const char* const movement_names[WB_KEYFRAME_TYPE_COUNT] = {"Move", "Rotate", "Pivot", "Scale", "Alpha", "Z"};

static const float same_time = 0.004f; // closer than this counts as the same

static selected_t* selected; // in order of layer and then index, so that one can be found quickly
static int selected_count, selected_room;
static copied_t* copied;
static int copied_count, copied_room;
static float seconds_moved; // since keys_start_move

static wb_vertex_t pose_at_start(int layer, wb_keyframe_type_t type);
static void give_animation(int layer, const char* animation);
static void free_name(const char* wanted, char name[WB_NAME_SIZE]);
static int add_key(int layer, wb_keyframe_t key);
static void remove_key(int layer, int index);
static int set_key(int layer, int index, wb_keyframe_t key);
static int find_selected(int layer, int index);

// ---- The pose ----

wb_vertex_t keys_get_pose(int layer, wb_keyframe_type_t type)
{
  // On a keyframe, give its own numbers instead of nearly the same ones.
  int index = keys_find(project.animation, layer, type, project.time);
  if (index >= 0)
  {
    wb_keyframe_t key = keys_get(layer, index);
    return (wb_vertex_t){.x = key.x, .y = key.y, .z = key.z};
  }
  float time = keys_drawn_time(project.animation, project.time);
  if (type == WB_KEYFRAME_TYPE_ALPHA)
    return (wb_vertex_t){.x = keys_find_alpha(layer, project.animation, time)};
  return wb_sprite_sample_animation(project.sprite, project.animation, layer, type, time);
}

void keys_set_pose(int layer, wb_keyframe_type_t type, wb_vertex_t value)
{
  const char* animation = project.animation;
  if (animation[0] == '\0' || layer == WB_NO_LAYER) return;
  if (type == WB_KEYFRAME_TYPE_Z) value.z = roundf(value.z); // files only have whole numbers
  give_animation(layer, animation);

  wb_keyframe_t key = {.type = type, .time = project.time, .x = value.x, .y = value.y, .z = value.z};
  int index = keys_find(animation, layer, type, key.time);
  if (index >= 0)
  {
    wb_keyframe_t old = keys_get(layer, index);
    key.time = old.time;
    key.easing = old.easing;
    set_key(layer, index, key);
    return;
  }

  // Nothing moves until the first keyframe of its kind, and then it jumps there. Someone who
  // starts in the middle wants to get there from the pose they can see at the start.
  bool is_first = true;
  int count;
  const wb_keyframe_t* keys = keys_list(layer, &count);
  for (int i = 0; i < count; i++)
    is_first = is_first && keys[i].type != (int)type;
  if (is_first && key.time > same_time)
  {
    wb_vertex_t pose = pose_at_start(layer, type);
    wb_keyframe_t start = {.type = type, .x = pose.x, .y = pose.y, .z = pose.z};
    add_key(layer, start);
    static bool has_said;
    if (!has_said) project_say("Also added a keyframe at the start, so that it moves from there");
    has_said = true;
  }
  add_key(layer, key);
}

float keys_find_alpha(int layer, const char* animation, float time)
{
  for (int i = layer; i != WB_NO_LAYER; i = wb_layer_get_parent(wb_sprite_layer_at(project.sprite, i)))
  {
    float moving = wb_sprite_sample_animation(project.sprite, animation, i, WB_KEYFRAME_TYPE_ALPHA, time).x;
    if (moving >= 0) return moving;
    float still = wb_layer_get_alpha(wb_sprite_layer_at(project.sprite, i));
    if (still >= 0) return still;
  }
  return 1;
}

float keys_drawn_time(const char* animation, float time)
{
  float length = wb_sprite_get_animation_length(project.sprite, animation);
  if (length > 0 && time >= length) return nextafterf(length, 0);
  return time;
}

static wb_vertex_t pose_at_start(int layer, wb_keyframe_type_t type)
{
  if (type == WB_KEYFRAME_TYPE_ALPHA) return (wb_vertex_t){.x = keys_find_alpha(layer, project.animation, 0)};
  return wb_sprite_sample_animation(project.sprite, project.animation, layer, type, 0);
}

// ---- Find ----

int keys_find(const char* animation, int layer, wb_keyframe_type_t type, float time)
{
  int count;
  const wb_keyframe_t* keys = wb_sprite_list_keyframes(project.sprite, animation, layer, &count);
  for (int i = 0; i < count; i++)
    if (keys[i].type == (int)type && fabsf(keys[i].time - time) < same_time) return i;
  return -1;
}

wb_keyframe_t keys_get(int layer, int index)
{
  return wb_sprite_get_keyframe(project.sprite, project.animation, layer, index);
}

int keys_count(int layer)
{
  return wb_sprite_keyframe_count(project.sprite, project.animation, layer);
}

const wb_keyframe_t* keys_list(int layer, int* count)
{
  return wb_sprite_list_keyframes(project.sprite, project.animation, layer, count);
}

float keys_next_time(float time, int direction)
{
  float best = INFINITY;
  int first = project.layer, last = project.layer;
  if (project.layer == WB_NO_LAYER || keys_count(project.layer) == 0)
  {
    first = 0;
    last = wb_sprite_layer_count(project.sprite) - 1;
  }
  for (int layer = first; layer <= last; layer++)
  {
    int count;
    const wb_keyframe_t* keys = keys_list(layer, &count);
    for (int i = 0; i < count; i++)
    {
      float distance = (keys[i].time - time) * direction;
      if (distance > same_time && distance < best) best = distance;
    }
  }
  return isfinite(best) ? time + best * direction : time;
}

// ---- Select ----

int keys_selected_count(void)
{
  return selected_count;
}

key_place_t keys_selected(int i)
{
  return selected[i].place;
}

bool keys_is_selected(int layer, int index)
{
  int i = find_selected(layer, index);
  if (i == keys_selected_count()) return false;
  key_place_t place = keys_selected(i);
  return place.layer == layer && place.index == index;
}

void keys_select(int layer, int index)
{
  if (keys_is_selected(layer, index)) return;
  selected_t* longer = with_room(selected, &selected_room, selected_count + 1, sizeof(*selected));
  if (longer == NULL)
  {
    project_say("There is not enough memory to select all of those");
    return;
  }
  selected = longer;
  int i = find_selected(layer, index);
  memmove(&selected[i + 1], &selected[i], (selected_count - i) * sizeof(*selected));
  selected[i] = (selected_t){.place = {layer, index}};
  selected_count++;
}

void keys_unselect(int layer, int index)
{
  if (!keys_is_selected(layer, index)) return;
  int i = find_selected(layer, index);
  selected_count--;
  memmove(&selected[i], &selected[i + 1], (selected_count - i) * sizeof(*selected));
}

void keys_select_all(void)
{
  keys_forget_selection();
  for (int layer = 0; layer < wb_sprite_layer_count(project.sprite); layer++)
  {
    int count = keys_count(layer);
    for (int i = 0; i < count; i++)
      keys_select(layer, i);
  }
}

void keys_forget_selection(void)
{
  selected_count = 0;
}

bool keys_share_easing(void)
{
  int count;
  const wb_keyframe_t* keys = NULL;
  wb_easing_t first = WB_EASING_IN_OUT_SINE;
  for (int i = 0; i < keys_selected_count(); i++)
  {
    key_place_t place = keys_selected(i);
    bool is_next_layer = i == 0 || place.layer != keys_selected(i - 1).layer;
    if (is_next_layer) keys = keys_list(place.layer, &count);
    if (i == 0) first = keys[place.index].easing;
    if (keys[place.index].easing != first) return false;
  }
  return true;
}

// Where it is in the selection, or where it would be.
static int find_selected(int layer, int index)
{
  int low = 0, high = keys_selected_count();
  while (low < high)
  {
    int middle = (low + high) / 2;
    key_place_t place = keys_selected(middle);
    bool is_before = place.layer < layer || (place.layer == layer && place.index < index);
    if (is_before) low = middle + 1;
    if (!is_before) high = middle;
  }
  return low;
}

// ---- Change ----

void keys_start_move(void)
{
  for (int i = 0; i < keys_selected_count(); i++)
  {
    selected[i].time_before = keys_get(selected[i].place.layer, selected[i].place.index).time;
  }
  seconds_moved = 0;
}

float keys_move(float seconds)
{
  if (keys_selected_count() == 0) return 0;
  // All of them stop when the first one reaches an end, so they stay as far apart.
  float length = wb_sprite_get_animation_length(project.sprite, project.animation);
  for (int i = 0; i < keys_selected_count(); i++)
  {
    float before = selected[i].time_before;
    if (before + seconds < 0) seconds = -before;
    if (before + seconds > length) seconds = length - before;
  }
  // Start with the one in the lead, so that they never pass each other.
  const bool is_later = seconds > seconds_moved;
  const int count = keys_selected_count();
  for (int i = 0; i < count; i++)
  {
    selected_t one = selected[is_later ? count - 1 - i : i];
    wb_keyframe_t key = keys_get(one.place.layer, one.place.index);
    key.time = keys_moved_time(one.time_before, seconds);
    set_key(one.place.layer, one.place.index, key);
  }
  seconds_moved = seconds;
  project_changed(count == 1 ? "Move keyframe" : "Move keyframes");
  return seconds;
}

float keys_moved_time(float before, float seconds)
{
  return roundf((before + seconds) * 10000) / 10000;
}

void keys_finish_move(void)
{
  for (int i = 0; i < keys_selected_count(); i++)
  {
    int layer = keys_selected(i).layer;
    wb_keyframe_t moved = keys_get(layer, keys_selected(i).index);
    for (int other = keys_count(layer) - 1; other >= 0; other--)
    {
      wb_keyframe_t key = keys_get(layer, other);
      if (other == keys_selected(i).index || key.type != moved.type ||
          fabsf(key.time - moved.time) >= same_time)
        continue;
      if (!keys_is_selected(layer, other)) remove_key(layer, other);
    }
  }
}

void keys_remove_selected(void)
{
  if (keys_selected_count() == 0) return;
  project_changed(keys_selected_count() == 1 ? "Delete keyframe" : "Delete keyframes");
  while (keys_selected_count() > 0)
  {
    key_place_t last = keys_selected(keys_selected_count() - 1);
    remove_key(last.layer, last.index);
  }
}

void keys_remove(int layer, int index)
{
  remove_key(layer, index);
  project_changed("Delete keyframe");
}

// Returns its index, or -1 if there is not enough memory.
static int add_key(int layer, wb_keyframe_t key)
{
  if (!wb_sprite_add_keyframe(project.sprite, project.animation, project_layer_name(layer), key)) return -1;
  int count, index = -1;
  const wb_keyframe_t* keys = keys_list(layer, &count);
  while (index + 1 < count && keys[index + 1].time <= key.time)
    index++;
  int i = find_selected(layer, index);
  while (i < keys_selected_count() && keys_selected(i).layer == layer)
    selected[i++].place.index++;
  return index;
}

// Returns its new index.
static int set_key(int layer, int index, wb_keyframe_t key)
{
  const int now = wb_sprite_set_keyframe(project.sprite, project.animation, layer, index, key);
  const bool was_selected = keys_is_selected(layer, index);
  int place = find_selected(layer, index); // in the selection, and its entry there moves too
  const selected_t one = was_selected ? selected[place] : (selected_t){0};

  // The ones that it passed each move by one, towards where it was.
  int later = was_selected ? place + 1 : place, earlier = place - 1;
  while (later < selected_count && selected[later].place.layer == layer && selected[later].place.index <= now)
  {
    selected[later].place.index--;
    if (was_selected) selected[place++] = selected[later];
    later++;
  }
  while (earlier >= 0 && selected[earlier].place.layer == layer && selected[earlier].place.index >= now)
  {
    selected[earlier].place.index++;
    if (was_selected) selected[place--] = selected[earlier];
    earlier--;
  }
  if (was_selected) selected[place] = one;
  if (was_selected) selected[place].place.index = now;
  return now;
}

static void remove_key(int layer, int index)
{
  wb_sprite_remove_keyframe(project.sprite, project.animation, layer, index);
  keys_unselect(layer, index);
  int i = find_selected(layer, index);
  while (i < keys_selected_count() && keys_selected(i).layer == layer)
    selected[i++].place.index--;
}

void keys_set_easing(wb_easing_t easing)
{
  for (int i = 0; i < keys_selected_count(); i++)
  {
    key_place_t place = keys_selected(i);
    wb_keyframe_t key = keys_get(place.layer, place.index);
    key.easing = easing;
    set_key(place.layer, place.index, key);
  }
  project_changed("Change easing");
}

void keys_copy(void)
{
  int count = keys_selected_count();
  if (count == 0) return;
  copied_t* longer = with_room(copied, &copied_room, count, sizeof(*copied));
  if (longer == NULL)
  {
    project_say("There is not enough memory to copy those");
    return;
  }
  copied = longer;
  copied_count = count;
  for (int i = 0; i < count; i++)
  {
    key_place_t place = keys_selected(i);
    copied[i].keyframe = keys_get(place.layer, place.index);
    snprintf(copied[i].layer, WB_NAME_SIZE, "%s", project_layer_name(place.layer));
  }
  project_say(count == 1 ? "Copied 1 keyframe" : "Copied %d keyframes", count);
}

void keys_paste(void)
{
  const char* animation = project.animation;
  if (copied_count == 0 || animation[0] == '\0') return;
  float first = INFINITY, last = 0;
  bool is_one_layer = true;
  for (int i = 0; i < copied_count; i++)
  {
    const copied_t* copy = &copied[i];
    first = fminf(first, copy->keyframe.time);
    is_one_layer = is_one_layer && strcmp(copy->layer, copied[0].layer) == 0;
  }
  keys_forget_selection();
  for (int i = 0; i < copied_count; i++)
  {
    // Keyframes from one layer can be pasted onto another. Otherwise each goes to its own.
    const copied_t* copy = &copied[i];
    int layer = wb_sprite_find_layer(project.sprite, copy->layer);
    if (is_one_layer && project.layer != WB_NO_LAYER) layer = project.layer;
    if (layer == WB_NO_LAYER) continue;
    wb_keyframe_t key = copy->keyframe;
    key.time += project.time - first;
    last = fmaxf(last, key.time);
    give_animation(layer, animation);
    int there = keys_find(animation, layer, key.type, key.time);
    there = there >= 0 ? set_key(layer, there, key) : add_key(layer, key);
    if (there >= 0) keys_select(layer, there);
  }
  if (last > wb_sprite_get_animation_length(project.sprite, animation))
  {
    wb_sprite_set_animation_length(project.sprite, animation, last);
    project_say("Made the animation longer to fit");
  }
  project_changed("Paste keyframes");
}

void keys_match_ends(void)
{
  const char* animation = project.animation;
  float length = wb_sprite_get_animation_length(project.sprite, animation);
  int count = 0;
  for (int layer = 0; layer < wb_sprite_layer_count(project.sprite); layer++)
  {
    for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
    {
      int first = -1, key_count;
      const wb_keyframe_t* keys = keys_list(layer, &key_count);
      for (int i = 0; i < key_count; i++)
        if (keys[i].type == type && (first < 0 || keys[i].time < keys[first].time)) first = i;
      if (first < 0) continue;
      wb_keyframe_t key = keys[first];
      if (key.time > same_time)
      {
        // It has not moved yet at the start.
        wb_vertex_t pose = pose_at_start(layer, type);
        key.x = pose.x;
        key.y = pose.y;
        key.z = pose.z;
      }
      key.time = length;
      int there = keys_find(animation, layer, type, length);
      if (there == first) continue;
      if (there >= 0) set_key(layer, there, key);
      if (there < 0) add_key(layer, key);
      count++;
    }
  }
  if (count > 0) project_say("The end now matches the start, so it repeats smoothly");
  if (count == 0) project_say("There are no keyframes to match yet");
  project_changed("Match the end to the start");
}

// ---- Animations ----

void keys_add_animation(void)
{
  char name[WB_NAME_SIZE];
  free_name("animation", name);
  if (wb_sprite_layer_count(project.sprite) == 0) return;
  for (int layer = 0; layer < wb_sprite_layer_count(project.sprite); layer++)
    wb_sprite_add_animation(project.sprite, name, project_layer_name(layer));
  wb_sprite_set_animation_length(project.sprite, name, 1);
  project_select_animation(name);
  project_changed("New animation");
}

void keys_duplicate_animation(void)
{
  char name[WB_NAME_SIZE], old[WB_NAME_SIZE];
  if (project.animation[0] == '\0') return;
  snprintf(old, sizeof(old), "%s", project.animation);
  free_name(old, name);
  for (int layer = 0; layer < wb_sprite_layer_count(project.sprite); layer++)
  {
    wb_sprite_add_animation(project.sprite, name, project_layer_name(layer));
    for (int i = 0; i < wb_sprite_keyframe_count(project.sprite, old, layer); i++)
      wb_sprite_add_keyframe(project.sprite, name, project_layer_name(layer),
                             wb_sprite_get_keyframe(project.sprite, old, layer, i));
  }
  wb_sprite_set_animation_length(project.sprite, name, wb_sprite_get_animation_length(project.sprite, old));
  wb_sprite_set_animation_looping(project.sprite, name, wb_sprite_is_animation_looping(project.sprite, old));
  project_select_animation(name);
  project_changed("Duplicate %s", old);
}

void keys_rename_animation(const char* name)
{
  if (strcmp(name, project.animation) == 0) return;
  if (!wb_sprite_rename_animation(project.sprite, project.animation, name))
  {
    project_say(name[0] == '\0' ? "An animation needs a name" : "\"%s\" is already used", name);
    return;
  }
  snprintf(project.animation, WB_NAME_SIZE, "%s", name);
  project_changed("Rename animation");
}

void keys_remove_animation(void)
{
  char old[WB_NAME_SIZE], next[WB_NAME_SIZE] = "";
  snprintf(old, sizeof(old), "%s", project.animation);
  if (old[0] == '\0') return;
  for (int i = 0; i < wb_sprite_animation_count(project.sprite); i++)
  {
    const char* name = wb_sprite_animation_name(project.sprite, i);
    if (strcmp(name, old) != 0) snprintf(next, sizeof(next), "%s", name);
  }
  wb_sprite_remove_animation(project.sprite, old);
  project_select_animation(next);
  project_changed("Delete %s", old);
}

void keys_set_length(float seconds)
{
  // Keyframes past the end would never play, so it stops at the last one.
  float last = 0.05f;
  for (int layer = 0; layer < wb_sprite_layer_count(project.sprite); layer++)
  {
    int count;
    const wb_keyframe_t* keys = keys_list(layer, &count);
    for (int i = 0; i < count; i++)
      last = fmaxf(last, keys[i].time);
  }
  if (seconds < last) project_say("It cannot end before its last keyframe, at %.2f s", last);
  seconds = fmaxf(seconds, last);
  wb_sprite_set_animation_length(project.sprite, project.animation, seconds);
  project.time = fminf(project.time, seconds);
  project_changed("Change length");
}

// ---- Helpers ----

// Does nothing if the layer already has it.
static void give_animation(int layer, const char* animation)
{
  if (wb_sprite_has_animation(project.sprite, animation, layer)) return;
  float length = wb_sprite_get_animation_length(project.sprite, animation);
  bool loops = wb_sprite_is_animation_looping(project.sprite, animation);
  wb_sprite_add_animation(project.sprite, animation, project_layer_name(layer));
  wb_sprite_set_animation_length(project.sprite, animation, length > 0 ? length : 1);
  wb_sprite_set_animation_looping(project.sprite, animation, loops);
}

// Adds a number to the wanted name if it is taken.
static void free_name(const char* wanted, char name[WB_NAME_SIZE])
{
  snprintf(name, WB_NAME_SIZE, "%s", wanted);
  for (int number = 2;; number++)
  {
    bool taken = false;
    for (int i = 0; i < wb_sprite_animation_count(project.sprite); i++)
      taken = taken || strcmp(wb_sprite_animation_name(project.sprite, i), name) == 0;
    if (!taken) return;
    project_number_name(wanted, number, name);
  }
}
