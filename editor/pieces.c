// How pieces are added and arranged
//
// Adding, moving or removing a layer changes the places of others. Everything here finds
// its layers again by name afterwards, and puts the list in the order that files keep.

#include "pieces.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "canvas.h"
#include "geometry.h"
#include "keys.h"
#include "layout.h"
#include "pose.h"
#include "room.h"

// Once find_drawing_order has been called:
static int* drawn; // every layer from back to front
static float* zs;  // of every layer, with its parents' added

static bool add_beside_selected(const char* wanted_name);
static void cut_out(int layer, wb_rect_t rect, wb_point_t lower_left);
static wb_point_t middle_of(wb_rect_t rect);
static void free_layer_name(const char* wanted, char name[WB_NAME_SIZE]);
static void sort_and_select(const char* name);
static bool move_past_all(int layer, int step);
static void move_past_next(int layer, int step);
static bool can_change_z(void);
static void come_forward(int layer, float distance);
static void swap_in_layout(int layer, int from, int to);
static int find_drawing_order(void);
static bool is_in_front(int a, int b);
static bool comes_with(int layer, int moved);
static float z_of(int layer);
static bool outlines_overlap(int a, int b);

// ---- Add and remove ----

void pieces_add(wb_rect_t rect)
{
  if (!add_beside_selected("piece")) return;
  cut_out(project.layer, rect, rect.origin);
  move_past_all(project.layer, 1);
  // It turns around its middle until someone moves its pivot.
  wb_layer_set_layout(wb_sprite_layer_at(project.sprite, project.layer),
                      (wb_layout_t){.pivot = middle_of(rect)});
  project_changed("New piece");
}

void pieces_add_bone(void)
{
  // At the selected layer's joint, or in the middle of the sprite.
  wb_point_t joint = middle_of(pose_bounds());
  if (project.layer != WB_NO_LAYER)
  {
    wb_layout_t layout = wb_layer_get_layout(wb_sprite_layer_at(project.sprite, project.layer));
    joint = plus(layout.pivot, layout.position);
  }
  if (!add_beside_selected("bone")) return;
  if (project.mode == MODE_CUT) project_set_mode(MODE_LAYOUT); // it is not in the picture
  wb_layer_set_layout(wb_sprite_layer_at(project.sprite, project.layer),
                      (wb_layout_t){.pivot = tidy_point(joint)});
  project_say("Drag layers onto it in the list, and they will move with it");
  project_changed("New bone");
}

void pieces_give_picture(wb_rect_t rect)
{
  // Around its pivot, so that nothing below it has to move.
  wb_layout_t layout = wb_layer_get_layout(wb_sprite_layer_at(project.sprite, project.layer));
  wb_point_t half = wb_point(rect.size.width / 2, rect.size.height / 2);
  cut_out(project.layer, rect, tidy_point(minus(layout.pivot, half)));
  wb_layer_set_hidden(wb_sprite_layer_at(project.sprite, project.layer), false);
  project_changed("Cut a picture for %s", project_layer_name(project.layer));
}

void pieces_duplicate(void)
{
  if (project.layer == WB_NO_LAYER) return;
  wb_sprite_t* sprite = project.sprite;
  const int old = project.layer;
  char name[WB_NAME_SIZE], old_name[WB_NAME_SIZE];
  snprintf(old_name, sizeof(old_name), "%s", project_layer_name(old));
  free_layer_name(old_name, name);
  int parent = wb_layer_get_parent(wb_sprite_layer_at(sprite, old));
  wb_layer_t* layer =
      wb_sprite_add_layer(sprite, name, parent != WB_NO_LAYER ? project_layer_name(parent) : NULL);
  if (layer == NULL) return;

  const wb_layer_t* original = wb_sprite_layer_at(sprite, old);
  wb_layer_set_z(layer, wb_layer_get_z(original));
  wb_layer_set_hidden(layer, wb_layer_is_hidden(original));
  wb_layer_set_layout(layer, wb_layer_get_layout(original));
  wb_layer_set_alpha(layer, wb_layer_get_alpha(original));
  for (int i = 0; i < 4 && wb_layer_has_picture(original); i++)
  {
    wb_corner_t corner = wb_layer_get_corner(original, i);
    wb_layer_set_vertex(layer, i, corner.position.x, corner.position.y);
    wb_layer_set_uv(layer, i, corner.uv.u, corner.uv.v);
    if (corner.follows != WB_NO_LAYER)
      wb_sprite_follow(sprite, name, i, project_layer_name(corner.follows), corner.halfway);
  }
  for (int i = 0; i < wb_sprite_animation_count(sprite); i++)
  {
    char animation[WB_NAME_SIZE];
    snprintf(animation, sizeof(animation), "%s", wb_sprite_animation_name(sprite, i));
    if (!wb_sprite_has_animation(sprite, animation, old)) continue;
    float length = wb_sprite_get_animation_length(sprite, animation);
    bool loops = wb_sprite_is_animation_looping(sprite, animation);
    wb_sprite_add_animation(sprite, animation, name);
    wb_sprite_set_animation_length(sprite, animation, length);
    wb_sprite_set_animation_looping(sprite, animation, loops);
    for (int j = 0; j < wb_sprite_keyframe_count(sprite, animation, old); j++)
      wb_sprite_add_keyframe(sprite, animation, name, wb_sprite_get_keyframe(sprite, animation, old, j));
  }
  sort_and_select(name);
  project_say("Duplicated %s. The copy is in the same place", old_name);
  project_changed("Duplicate %s", old_name);
}

void pieces_remove(void)
{
  if (project.layer == WB_NO_LAYER) return;
  char name[WB_NAME_SIZE];
  snprintf(name, sizeof(name), "%s", project_layer_name(project.layer));
  int before = wb_sprite_layer_count(project.sprite);
  if (!wb_sprite_remove_layer(project.sprite, project.layer)) return;
  keys_forget_selection();
  project_select(WB_NO_LAYER);
  int children = before - wb_sprite_layer_count(project.sprite) - 1;
  if (children > 0) project_say("Deleted %s and the %d below it", name, children);
  if (children == 0) project_say("Deleted %s", name);
  project_changed("Delete %s", name);
}

void pieces_rename(int layer, const char* name)
{
  if (strcmp(name, project_layer_name(layer)) == 0) return;
  if (wb_sprite_rename_layer(project.sprite, layer, name))
    project_changed("Rename layer");
  else
    project_say(name[0] == '\0' ? "A layer needs a name" : "\"%s\" is already used", name);
}

// ---- Parents ----

void pieces_set_parent(int layer, int parent)
{
  wb_sprite_t* sprite = project.sprite;
  if (parent == wb_layer_get_parent(wb_sprite_layer_at(sprite, layer))) return;
  layout_mesh();
  const wb_matrix_t bone = *wb_layer_get_matrix(wb_sprite_layer_at(sprite, layer));
  const float z = z_of(layer);
  char name[WB_NAME_SIZE], parent_name[WB_NAME_SIZE];
  snprintf(name, sizeof(name), "%s", project_layer_name(layer));
  snprintf(parent_name, sizeof(parent_name), "%s", project_layer_name(parent));
  if (!wb_sprite_move_layer(sprite, layer, parent))
  {
    project_say("%s cannot go inside itself", name);
    return;
  }
  sort_and_select(name);
  layout_put(project.layer, &bone);
  parent = wb_layer_get_parent(wb_sprite_layer_at(sprite, project.layer)); // sorting can move it
  wb_layer_set_z(wb_sprite_layer_at(sprite, project.layer),
                 lroundf(z - (parent != WB_NO_LAYER ? z_of(parent) : 0)));
  if (parent != WB_NO_LAYER) project_say("%s now moves with %s", name, parent_name);
  if (parent == WB_NO_LAYER) project_say("%s now moves on its own", name);
  project_changed("Change what %s moves with", name);
}

bool pieces_is_below(int layer, int ancestor)
{
  while (layer != WB_NO_LAYER)
  {
    layer = wb_layer_get_parent(wb_sprite_layer_at(project.sprite, layer));
    if (layer == ancestor) return layer != WB_NO_LAYER;
  }
  return false;
}

// ---- Which is in front ----

void pieces_bring_forward(int layer)
{
  move_past_next(layer, 1);
}

void pieces_send_backward(int layer)
{
  move_past_next(layer, -1);
}

void pieces_bring_to_front(int layer)
{
  if (move_past_all(layer, 1)) project_changed("Bring %s to front", project_layer_name(layer));
}

void pieces_send_to_back(int layer)
{
  if (move_past_all(layer, -1)) project_changed("Send %s to back", project_layer_name(layer));
}

// Takes the layers below it past every other one. The step is 1 for the front and -1 for the back. Returns
// false if they are already there.
static bool move_past_all(int layer, int step)
{
  if (!can_change_z()) return false;
  const int count = find_drawing_order();
  int last = WB_NO_LAYER, goal = WB_NO_LAYER; // the one with the furthest to go, and the one to pass
  for (int i = 0; i < count; i++)
  {
    int next = drawn[step > 0 ? i : count - 1 - i];
    if (project_is_bone(next)) continue;
    if (!comes_with(next, layer))
      goal = next;
    else if (last == WB_NO_LAYER)
      last = next;
  }
  if (last == WB_NO_LAYER || goal == WB_NO_LAYER) return false;
  if (step > 0 ? is_in_front(last, goal) : is_in_front(goal, last)) return false;
  come_forward(layer, zs[goal] - zs[last] + step);
  return true;
}

// Goes past the next layer that it touches, because passing any other changes nothing that you can see.
// The layers below it do not count, because they come too.
static void move_past_next(int layer, int step)
{
  if (!can_change_z()) return;
  const int count = find_drawing_order();
  int from = 0;
  if (count == 0) return;
  while (from < count && drawn[from] != layer)
    from++;
  int to = from + step;
  while (to >= 0 && to < count &&
         (wb_layer_is_hidden(wb_sprite_layer_at(project.sprite, drawn[to])) || project_is_bone(drawn[to]) ||
          comes_with(drawn[to], layer) || !outlines_overlap(layer, drawn[to])))
    to += step;
  if (to < 0 || to >= count)
  {
    project_say(step > 0 ? "%s is already in front of everything else it touches"
                         : "%s is already behind everything else it touches",
                project_layer_name(layer));
    return;
  }
  const int passed = drawn[to];
  project_say(step > 0 ? "Now in front of %s" : "Now behind %s", project_layer_name(passed));
  if (project.mode == MODE_ANIMATE)
  {
    // With the same z, the later one in the list is in front.
    bool needs_more = step > 0 ? layer < passed : layer > passed;
    come_forward(layer, zs[passed] - zs[layer] + (needs_more ? step : 0));
  }
  else
  {
    swap_in_layout(layer, from, to);
  }
  project_changed(step > 0 ? "Bring %s forward" : "Send %s backward", project_layer_name(layer));
}

static bool can_change_z(void)
{
  if (project.mode != MODE_ANIMATE || project.animation[0] != '\0') return true;
  project_say("Make an animation first, in the timeline below");
  return false;
}

// At least this far, because a keyframe can only have a whole number.
static void come_forward(int layer, float distance)
{
  project.is_playing = false;
  wb_vertex_t pose = pose_get(layer, WB_KEYFRAME_TYPE_Z);
  pose.z = distance > 0 ? ceilf(pose.z + distance) : floorf(pose.z + distance);
  pose_set(layer, WB_KEYFRAME_TYPE_Z, pose);
}

// Moves a layer to another place in the drawing order. It takes the z of the one it passes, and then only
// those that are out of order are raised, so that nothing else seems to change.
static void swap_in_layout(int layer, int from, int to)
{
  const int step = to > from ? 1 : -1, passed = drawn[to];
  for (int i = from; i != to; i += step)
    drawn[i] = drawn[i + step];
  drawn[to] = layer;

  const int count = wb_sprite_layer_count(project.sprite);
  const float old = zs[layer];
  int before = WB_NO_LAYER;
  zs[layer] = zs[passed];
  for (int i = 0; i < count; i++)
  {
    int next = drawn[i];
    if (next != layer && (project_is_bone(next) || comes_with(next, layer))) continue;
    if (before != WB_NO_LAYER) zs[next] = fmaxf(zs[next], next > before ? zs[before] : zs[before] + 1);
    before = next;
  }
  for (int i = 0; i < count; i++)
    if (i != layer && comes_with(i, layer)) zs[i] += zs[layer] - old;

  for (int i = 0; i < count; i++)
  {
    wb_layer_t* self = wb_sprite_layer_at(project.sprite, i);
    int parent = wb_layer_get_parent(self);
    wb_layer_set_z(self, lroundf(zs[i] - (parent != WB_NO_LAYER ? zs[parent] : 0)));
  }
}

// In the pose that is being edited. Returns how many layers there are, or 0 if there is not enough memory.
static int find_drawing_order(void)
{
  const int count = wb_sprite_layer_count(project.sprite);
  static int drawn_room, zs_room;
  int* more_drawn = with_room(drawn, &drawn_room, count, sizeof(*drawn));
  if (more_drawn != NULL) drawn = more_drawn;
  float* more_zs = with_room(zs, &zs_room, count, sizeof(*zs));
  if (more_zs != NULL) zs = more_zs;
  if (more_drawn == NULL || more_zs == NULL) return 0;
  pose_mesh(project.time);
  for (int i = 0; i < count; i++)
  {
    zs[i] = z_of(i);
    int at = i;
    while (at > 0 && zs[drawn[at - 1]] > zs[i])
    {
      drawn[at] = drawn[at - 1];
      at--;
    }
    drawn[at] = i;
  }
  return count;
}

static bool is_in_front(int a, int b)
{
  return zs[a] != zs[b] ? zs[a] > zs[b] : a > b;
}

static bool comes_with(int layer, int moved)
{
  return layer == moved || pieces_is_below(layer, moved);
}

// As it was last drawn, with its parents' added.
static float z_of(int layer)
{
  return wb_layer_get_movement(wb_sprite_layer_at(project.sprite, layer), WB_KEYFRAME_TYPE_Z).z;
}

static bool outlines_overlap(int a, int b)
{
  wb_point_t first[4], second[4];
  wb_sprite_get_outline(project.sprite, a, first);
  wb_sprite_get_outline(project.sprite, b, second);
  float left[2] = {INFINITY, INFINITY}, right[2] = {-INFINITY, -INFINITY}, bottom[2] = {INFINITY, INFINITY},
        top[2] = {-INFINITY, -INFINITY};
  for (int i = 0; i < 8; i++)
  {
    wb_point_t corner = i < 4 ? first[i] : second[i - 4];
    left[i / 4] = fminf(left[i / 4], corner.x);
    right[i / 4] = fmaxf(right[i / 4], corner.x);
    bottom[i / 4] = fminf(bottom[i / 4], corner.y);
    top[i / 4] = fmaxf(top[i / 4], corner.y);
  }
  return left[0] < right[1] && left[1] < right[0] && bottom[0] < top[1] && bottom[1] < top[0];
}

// ---- Joints ----

int pieces_join_to_parent(int layer)
{
  int parent = wb_layer_get_parent(wb_sprite_layer_at(project.sprite, layer)), count = 0;
  if (parent == WB_NO_LAYER) return 0;
  layout_mesh();
  for (int i = 0; i < 4; i++)
  {
    if (!layout_corners_touch(layer, i, parent)) continue;
    layout_follow(layer, i, parent, false);
    count++;
  }
  if (count > 0) project_changed("Join %s to %s", project_layer_name(layer), project_layer_name(parent));
  return count;
}

// ---- Helpers ----

// Adds an empty layer under the same parent as the selected one, and selects it.
static bool add_beside_selected(const char* wanted_name)
{
  char name[WB_NAME_SIZE], parent[WB_NAME_SIZE] = "";
  free_layer_name(wanted_name, name);
  if (project.layer != WB_NO_LAYER)
    snprintf(parent, sizeof(parent), "%s",
             project_layer_name(wb_layer_get_parent(wb_sprite_layer_at(project.sprite, project.layer))));
  if (wb_sprite_add_layer(project.sprite, name, parent[0] != '\0' ? parent : NULL) == NULL) return false;

  // The same animations as every other layer, so that they all show up when it is saved.
  int place = wb_sprite_find_layer(project.sprite, name);
  for (int i = 0; i < wb_sprite_animation_count(project.sprite); i++)
  {
    const char* animation = wb_sprite_animation_name(project.sprite, i);
    float length = wb_sprite_get_animation_length(project.sprite, animation);
    bool loops = wb_sprite_is_animation_looping(project.sprite, animation);
    if (wb_sprite_has_animation(project.sprite, animation, place)) continue;
    char copy[WB_NAME_SIZE]; // adding can move the name
    snprintf(copy, sizeof(copy), "%s", animation);
    wb_sprite_add_animation(project.sprite, copy, name);
    wb_sprite_set_animation_length(project.sprite, copy, length);
    wb_sprite_set_animation_looping(project.sprite, copy, loops);
  }
  sort_and_select(name);
  return true;
}

// Gives a layer a part of the picture. Its shape is the same size.
static void cut_out(int layer, wb_rect_t rect, wb_point_t lower_left)
{
  wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  for (int i = 0; i < 4; i++)
  {
    wb_point_t across = wb_point((i % 2) * rect.size.width, (i / 2) * rect.size.height);
    wb_point_t place = plus(lower_left, across), cut = plus(rect.origin, across);
    wb_layer_set_vertex(self, i, place.x, place.y);
    wb_layer_set_uv(self, i, cut.x, cut.y / project_picture_height());
  }
}

static wb_point_t middle_of(wb_rect_t rect)
{
  return wb_point(rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2);
}

static void sort_and_select(const char* name)
{
  char copy[WB_NAME_SIZE];
  snprintf(copy, sizeof(copy), "%s", name);
  wb_sprite_sort_layers(project.sprite);
  keys_forget_selection();
  project_select_named(copy);
}

static void free_layer_name(const char* wanted, char name[WB_NAME_SIZE])
{
  snprintf(name, WB_NAME_SIZE, "%s", wanted);
  for (int number = 2; wb_sprite_find_layer(project.sprite, name) != WB_NO_LAYER; number++)
    project_number_name(wanted, number, name);
}
