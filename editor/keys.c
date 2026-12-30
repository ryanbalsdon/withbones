// How keyframes are edited
//
// A keyframe's place is its layer and its index in that layer's list for the animation, and
// those lists are in no special order. Removing one moves the later indexes down, so
// everything here that removes goes backwards.
//
// keys_set_pose is what most editing comes down to. Dragging in the main area and typing in
// the side panel both call it, and it makes a keyframe when there is none.

#include "keys.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MOST_SELECTED = 4096 };

typedef struct {
  char layer[WB_NAME_SIZE];
  wb_keyframe_t keyframe;
} copied_t;

const char* const movement_names[WB_KEYFRAME_TYPE_COUNT] = {"Move", "Rotate", "Pivot", "Scale", "Alpha"};

static const float same_time = 0.004f; // closer than this counts as the same

static key_place_t selected[MOST_SELECTED];
static float times_before[MOST_SELECTED];
static int selected_count;
static copied_t copied[MOST_SELECTED];
static int copied_count;

static wb_vertex_t no_movement(wb_keyframe_type_t type);
static void give_animation(int layer, const char* animation);
static void free_name(const char* wanted, char name[WB_NAME_SIZE]);
static void remove_key(int layer, int index);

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
  give_animation(layer, animation);

  wb_keyframe_t key = {.type = type,
                       .time = project.time,
                       .x = value.x,
                       .y = value.y,
                       .z = value.z,
                       .enter = WB_ENTER_EASE,
                       .leave = WB_LEAVE_EASE};
  int index = keys_find(animation, layer, type, key.time);
  if (index >= 0)
  {
    wb_keyframe_t old = keys_get(layer, index);
    key.time = old.time;
    key.enter = old.enter;
    key.leave = old.leave;
    wb_sprite_set_keyframe(project.sprite, animation, layer, index, key);
    return;
  }

  // The first keyframe of its kind would hold its pose all the way through. Someone who
  // starts in the middle wants to get there from the pose they can see at the start.
  bool is_first = true;
  for (int i = 0; i < keys_count(layer); i++)
    is_first = is_first && keys_get(layer, i).type != (int)type;
  if (is_first && key.time > same_time)
  {
    wb_vertex_t rest = no_movement(type);
    if (type == WB_KEYFRAME_TYPE_ALPHA) rest.x = keys_find_alpha(layer, animation, 0);
    wb_keyframe_t start = {
        .type = type, .x = rest.x, .y = rest.y, .z = rest.z, .enter = WB_ENTER_EASE, .leave = WB_LEAVE_EASE};
    wb_sprite_add_keyframe(project.sprite, animation, project_layer_name(layer), start);
    static bool has_said;
    if (!has_said) project_say("Also added a keyframe at the start, so that it moves from there");
    has_said = true;
  }
  wb_sprite_add_keyframe(project.sprite, animation, project_layer_name(layer), key);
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

static wb_vertex_t no_movement(wb_keyframe_type_t type)
{
  if (type == WB_KEYFRAME_TYPE_SCALE) return (wb_vertex_t){.x = 1, .y = 1, .z = 1};
  return (wb_vertex_t){.x = 0, .y = 0, .z = 0};
}

// ---- Find ----

int keys_find(const char* animation, int layer, wb_keyframe_type_t type, float time)
{
  for (int i = 0; i < wb_sprite_keyframe_count(project.sprite, animation, layer); i++)
  {
    wb_keyframe_t key = wb_sprite_get_keyframe(project.sprite, animation, layer, i);
    if (key.type == (int)type && fabsf(key.time - time) < same_time) return i;
  }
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
    for (int i = 0; i < keys_count(layer); i++)
    {
      float distance = (keys_get(layer, i).time - time) * direction;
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
  return selected[i];
}

bool keys_is_selected(int layer, int index)
{
  for (int i = 0; i < selected_count; i++)
    if (selected[i].layer == layer && selected[i].index == index) return true;
  return false;
}

void keys_select(int layer, int index)
{
  if (selected_count == MOST_SELECTED || keys_is_selected(layer, index)) return;
  selected[selected_count++] = (key_place_t){layer, index};
}

void keys_unselect(int layer, int index)
{
  for (int i = 0; i < selected_count; i++)
  {
    if (selected[i].layer != layer || selected[i].index != index) continue;
    selected[i] = selected[--selected_count];
    return;
  }
}

void keys_select_all(void)
{
  keys_forget_selection();
  for (int layer = 0; layer < wb_sprite_layer_count(project.sprite); layer++)
    for (int i = 0; i < keys_count(layer); i++)
      keys_select(layer, i);
}

void keys_forget_selection(void)
{
  selected_count = 0;
}

// ---- Change ----

void keys_start_move(void)
{
  for (int i = 0; i < selected_count; i++)
    times_before[i] = keys_get(selected[i].layer, selected[i].index).time;
}

void keys_move(float seconds)
{
  // All of them stop when the first one reaches an end, so they stay as far apart.
  float length = wb_sprite_get_animation_length(project.sprite, project.animation);
  for (int i = 0; i < selected_count; i++)
  {
    if (times_before[i] + seconds < 0) seconds = -times_before[i];
    if (times_before[i] + seconds > length) seconds = length - times_before[i];
  }
  for (int i = 0; i < selected_count; i++)
  {
    wb_keyframe_t key = keys_get(selected[i].layer, selected[i].index);
    key.time = roundf((times_before[i] + seconds) * 10000) / 10000;
    wb_sprite_set_keyframe(project.sprite, project.animation, selected[i].layer, selected[i].index, key);
  }
  project_changed(selected_count == 1 ? "Move keyframe" : "Move keyframes");
}

void keys_finish_move(void)
{
  for (int i = 0; i < selected_count; i++)
  {
    int layer = selected[i].layer;
    wb_keyframe_t moved = keys_get(layer, selected[i].index);
    for (int other = keys_count(layer) - 1; other >= 0; other--)
    {
      wb_keyframe_t key = keys_get(layer, other);
      if (other == selected[i].index || key.type != moved.type || fabsf(key.time - moved.time) >= same_time)
        continue;
      if (!keys_is_selected(layer, other)) remove_key(layer, other);
    }
  }
}

void keys_remove_selected(void)
{
  if (selected_count == 0) return;
  project_changed(selected_count == 1 ? "Delete keyframe" : "Delete keyframes");
  while (selected_count > 0)
    remove_key(selected[selected_count - 1].layer, selected[selected_count - 1].index);
}

void keys_remove(int layer, int index)
{
  remove_key(layer, index);
  project_changed("Delete keyframe");
}

// Also corrects the selection.
static void remove_key(int layer, int index)
{
  wb_sprite_remove_keyframe(project.sprite, project.animation, layer, index);
  keys_unselect(layer, index);
  for (int i = 0; i < selected_count; i++)
    if (selected[i].layer == layer && selected[i].index > index) selected[i].index--;
}

void keys_set_enter(wb_enter_t enter)
{
  for (int i = 0; i < selected_count; i++)
  {
    wb_keyframe_t key = keys_get(selected[i].layer, selected[i].index);
    key.enter = enter;
    wb_sprite_set_keyframe(project.sprite, project.animation, selected[i].layer, selected[i].index, key);
  }
  project_changed("Change how keyframes are entered");
}

void keys_set_leave(wb_leave_t leave)
{
  for (int i = 0; i < selected_count; i++)
  {
    wb_keyframe_t key = keys_get(selected[i].layer, selected[i].index);
    key.leave = leave;
    wb_sprite_set_keyframe(project.sprite, project.animation, selected[i].layer, selected[i].index, key);
  }
  project_changed("Change how keyframes are left");
}

void keys_copy(void)
{
  if (selected_count == 0) return;
  copied_count = selected_count;
  for (int i = 0; i < selected_count; i++)
  {
    copied[i].keyframe = keys_get(selected[i].layer, selected[i].index);
    snprintf(copied[i].layer, WB_NAME_SIZE, "%s", project_layer_name(selected[i].layer));
  }
  project_say(copied_count == 1 ? "Copied 1 keyframe" : "Copied %d keyframes", copied_count);
}

void keys_paste(void)
{
  const char* animation = project.animation;
  if (copied_count == 0 || animation[0] == '\0') return;
  float first = INFINITY, last = 0;
  bool is_one_layer = true;
  for (int i = 0; i < copied_count; i++)
  {
    first = fminf(first, copied[i].keyframe.time);
    is_one_layer = is_one_layer && strcmp(copied[i].layer, copied[0].layer) == 0;
  }
  keys_forget_selection();
  for (int i = 0; i < copied_count; i++)
  {
    // Keyframes from one layer can be pasted onto another. Otherwise each goes to its own.
    int layer = wb_sprite_find_layer(project.sprite, copied[i].layer);
    if (is_one_layer && project.layer != WB_NO_LAYER) layer = project.layer;
    if (layer == WB_NO_LAYER) continue;
    wb_keyframe_t key = copied[i].keyframe;
    key.time += project.time - first;
    last = fmaxf(last, key.time);
    give_animation(layer, animation);
    int there = keys_find(animation, layer, key.type, key.time);
    if (there >= 0) wb_sprite_set_keyframe(project.sprite, animation, layer, there, key);
    if (there < 0) wb_sprite_add_keyframe(project.sprite, animation, project_layer_name(layer), key);
    keys_select(layer, keys_find(animation, layer, key.type, key.time));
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
      int first = -1;
      for (int i = 0; i < keys_count(layer); i++)
        if (keys_get(layer, i).type == type &&
            (first < 0 || keys_get(layer, i).time < keys_get(layer, first).time))
          first = i;
      if (first < 0) continue;
      wb_keyframe_t key = keys_get(layer, first);
      key.time = length;
      int there = keys_find(animation, layer, type, length);
      if (there == first) continue;
      if (there >= 0) wb_sprite_set_keyframe(project.sprite, animation, layer, there, key);
      if (there < 0) wb_sprite_add_keyframe(project.sprite, animation, project_layer_name(layer), key);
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
    for (int i = 0; i < keys_count(layer); i++)
      last = fmaxf(last, keys_get(layer, i).time);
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
