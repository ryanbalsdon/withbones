// The side panel
//
// inspector_run stacks up sections about whatever is selected: the layer, its pose, the
// selected keyframes and its corners. With nothing selected, it says what to do next.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "canvas.h"
#include "frame.h"
#include "keys.h"
#include "layout.h"
#include "panels.h"
#include "pieces.h"
#include "pose.h"
#include "rect.h"
#include "shape.h"
#include "theme.h"
#include "ui.h"

#define LINE (ui_is_compact() ? 38 : 28)
enum { GAP = 10 };

static float height_last_time = 600;

static void run_layer(wb_rect_t* area);
static void run_pose(wb_rect_t* area);
static void run_pose_line(wb_rect_t* area, wb_keyframe_type_t type);
static void run_keyframe_marker(wb_rect_t area, wb_keyframe_type_t type);
static void run_reset_marker(wb_rect_t area, wb_keyframe_type_t type);
static void run_keyframes(wb_rect_t* area);
static void run_corners(wb_rect_t* area);
static void run_bone(wb_rect_t* area);
static void run_corner(wb_rect_t* area, int corner);
static void run_guide(wb_rect_t* area);
static void run_sprite(wb_rect_t* area);
static void run_frame(wb_rect_t* area);
static void heading(wb_rect_t* area, const char* text);
static wb_rect_t line(wb_rect_t* area);
static int choose_layer(wb_rect_t rect, const char* label, const char* shown, const char* none, int layer,
                        bool is_parent);

void inspector_run(wb_rect_t area)
{
  ui_touch("inspector", area);
  draw_rect(area, COLOUR_PANEL);
  draw_rect(wb_rect(area.origin.x, area.origin.y, 1, area.size.height), COLOUR_EDGE);
  wb_rect_t content = ui_start_scroll(area, "inspector scroll", height_last_time);
  wb_rect_t rest =
      wb_rect(content.origin.x + 14, content.origin.y, content.size.width - 28, content.size.height);
  const float top = top_of(rest);
  ui_push(project.layer);
  layout_mesh(); // for finding which corners touch
  cut_top(&rest, 6);
  if (project.layer == WB_NO_LAYER) run_guide(&rest);
  if (project.layer != WB_NO_LAYER) run_layer(&rest);
  if (project.layer != WB_NO_LAYER && project.mode != MODE_CUT) run_pose(&rest);
  if (project.mode == MODE_ANIMATE && keys_selected_count() > 0) run_keyframes(&rest);
  if (project_is_bone(project.layer))
    run_bone(&rest);
  else if (project.layer != WB_NO_LAYER)
    run_corners(&rest);
  ui_pop();
  height_last_time = top - top_of(rest) + 12;
  ui_finish_scroll();
}

// ---- The layer ----

static void run_layer(wb_rect_t* area)
{
  const int layer = project.layer;
  wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  heading(area, project_is_bone(layer) ? "BONE" : "LAYER");
  char name[WB_NAME_SIZE];
  snprintf(name, sizeof(name), "%s", wb_layer_get_name(self));
  if (ui_text_field(line(area), "layer name", name, sizeof(name), "Name")) pieces_rename(layer, name);

  wb_rect_t row = line(area);
  int parent = wb_layer_get_parent(self);
  ui_text(cut_left(&row, 88), "Moves with", COLOUR_QUIET);
  int chosen = choose_layer(row, "parent", parent == WB_NO_LAYER ? "Nothing" : project_layer_name(parent),
                            "Nothing", layer, true);
  ui_tip("Its parent. When that moves, this does too");
  if (chosen != -2)
  {
    pieces_set_parent(layer, chosen);
    return;
  }

  if (project_is_bone(layer)) return; // the rest is about its picture
  row = line(area);
  ui_text(cut_left(&row, 76), "Order", COLOUR_QUIET);
  if (ui_button(cut_left(&row, 50), ICON_NONE, "Back", BUTTON_NORMAL)) pieces_send_to_back(layer);
  ui_tip("Draw it and the layers below it behind everything");
  if (ui_icon_button(cut_left(&row, 28), ICON_BACKWARD, "Behind the next one that it touches ([)", false))
    pieces_send_backward(layer);
  if (ui_icon_button(cut_left(&row, 28), ICON_FORWARD, "In front of the next one that it touches (])", false))
    pieces_bring_forward(layer);
  if (ui_button(row, ICON_NONE, "Front", BUTTON_NORMAL)) pieces_bring_to_front(layer);
  ui_tip("Draw it and the layers below it in front of everything");

  bool shown = !wb_layer_is_hidden(self);
  if (ui_switch(line(area), "Shown", &shown))
  {
    wb_layer_set_hidden(self, !shown);
    project_changed(shown ? "Show %s" : "Hide %s", wb_layer_get_name(self));
  }
  ui_tip("A hidden layer can still move the ones below it");
}

// ---- The pose ----

static void run_pose(wb_rect_t* area)
{
  bool animates = project.mode == MODE_ANIMATE;
  if (animates && project.animation[0] == '\0') return;
  char title[80];
  snprintf(title, sizeof(title), "POSE AT %.2f s", project.time);
  heading(area, animates ? title : "LAYOUT");
  run_pose_line(area, WB_KEYFRAME_TYPE_TRANSLATION);
  run_pose_line(area, WB_KEYFRAME_TYPE_ROTATION);
  // A layout only scales pictures.
  if (animates || !project_is_bone(project.layer)) run_pose_line(area, WB_KEYFRAME_TYPE_SCALE);
  run_pose_line(area, WB_KEYFRAME_TYPE_PIVOT);
  run_pose_line(area, WB_KEYFRAME_TYPE_ALPHA);
  run_pose_line(area, WB_KEYFRAME_TYPE_Z);
}

static void run_pose_line(wb_rect_t* area, wb_keyframe_type_t type)
{
  const number_style_t pixels = {0.25f, -100000, 100000, 1, NULL}, degrees = {1, -100000, 100000, 1, "°"},
                       percent = {1, -10000, 10000, 0, "%"}, alpha = {1, 0, 100, 0, "%"},
                       whole = {1, -100000, 100000, 0, NULL};
  const int layer = project.layer;
  wb_rect_t row = line(area);
  ui_push(type);
  wb_rect_t marker = cut_left(&row, 22);
  if (project.mode == MODE_ANIMATE) run_keyframe_marker(marker, type);
  // A bone's pivot has no picture to go back to the middle of.
  bool can_reset = type != WB_KEYFRAME_TYPE_PIVOT || !project_is_bone(layer);
  if (project.mode != MODE_ANIMATE && can_reset) run_reset_marker(marker, type);
  wb_vertex_t value = pose_get(layer, type);
  ui_text(cut_left(&row, 62), movement_names[type], project.tool == type ? COLOUR_TEXT : COLOUR_QUIET);
  bool changed = false;
  if (type == WB_KEYFRAME_TYPE_ROTATION)
  {
    changed = ui_number(row, "##angle", &value.z, &degrees);
  }
  else if (type == WB_KEYFRAME_TYPE_Z)
  {
    changed = ui_number(row, "##z", &value.z, &whole);
    ui_tip("Higher is in front. The layers below it come too");
  }
  else if (type == WB_KEYFRAME_TYPE_ALPHA)
  {
    float solid = value.x * 100;
    changed = ui_number(row, "##alpha", &solid, &alpha);
    if (changed) value.x = solid / 100;
    ui_tip("From invisible to solid. Layers below it are the same, unless they have their own");
  }
  else if (type == WB_KEYFRAME_TYPE_SCALE && project.mode != MODE_ANIMATE && !shape_has_two_scales(layer))
  {
    float both = value.x * 100;
    changed = ui_number(row, "##scale", &both, &percent);
    if (changed) value.x = value.y = both / 100;
  }
  else
  {
    bool is_scale = type == WB_KEYFRAME_TYPE_SCALE;
    // A layout says where the pivot is, and a keyframe how far it moves.
    bool is_place = type == WB_KEYFRAME_TYPE_PIVOT && project.mode != MODE_ANIMATE;
    wb_point_t old = wb_point(value.x, value.y), shown = project_distance_to_pixels(old);
    if (is_scale) shown = wb_point(old.x * 100, old.y * 100);
    if (is_place) shown = project_place_to_pixels(old);
    wb_rect_t left = cut_left(&row, row.size.width / 2);
    left.size.width -= 4;
    bool x_changed = ui_number(left, "x", &shown.x, is_scale ? &percent : &pixels);
    bool y_changed = ui_number(row, "y", &shown.y, is_scale ? &percent : &pixels);
    wb_point_t now = project_distance_from_pixels(shown);
    if (is_scale) now = wb_point(shown.x / 100, shown.y / 100);
    if (is_place) now = project_place_from_pixels(shown);
    if (x_changed) value.x = now.x;
    if (y_changed) value.y = now.y;
    changed = x_changed || y_changed;
  }
  if (changed)
  {
    project.is_playing = false;
    pose_choose_tool(type);
    pose_set(layer, type, value);
    project_changed("%s %s", movement_names[type], project_layer_name(layer));
  }
  ui_pop();
}

// Shows whether there is a keyframe here, and adds or removes it.
static void run_keyframe_marker(wb_rect_t area, wb_keyframe_type_t type)
{
  const int layer = project.layer;
  int index = keys_find(project.animation, layer, type, project.time);
  touch_t touch = ui_touch("keyframe marker", area);
  ui_tip(index >= 0 ? "Delete this keyframe" : "Add a keyframe here");
  if (touch.over) ui_set_cursor(CURSOR_HAND);
  skin_icon(ICON_KEY + type, wb_point(area.origin.x + 8, centre_of(area).y), 17,
            index >= 0 ? pose_colour(type) : faded(COLOUR_FAINT, 0.55f + touch.hover * 0.45f), touch.hover,
            touch.press);
  if (!touch.clicked) return;
  if (index >= 0)
  {
    keys_remove(layer, index);
    return;
  }
  keys_set_pose(layer, type, keys_get_pose(layer, type));
  project_changed("Add keyframe");
}

// Shows whether the layout does this to the layer, and undoes it.
static void run_reset_marker(wb_rect_t area, wb_keyframe_type_t type)
{
  static const char* const tips[WB_KEYFRAME_TYPE_COUNT] = {
      "Take this movement away",         "Take this turn away",          "Put the pivot back in the middle",
      "Back to its size in the picture", "Use its parent's alpha again", "Go back to its parent's z"};
  const int layer = project.layer;
  wb_vertex_t value = pose_get(layer, type), start = wb_vertex_xy(0, 0);
  if (type == WB_KEYFRAME_TYPE_SCALE) start = (wb_vertex_t){.x = 1, .y = 1, .z = 1};
  if (type == WB_KEYFRAME_TYPE_PIVOT) start = shape_get_middle(layer);
  if (type == WB_KEYFRAME_TYPE_ALPHA)
  {
    value.x = wb_layer_get_alpha(wb_sprite_layer_at(project.sprite, layer));
    start.x = WB_NO_ALPHA;
  }
  float distance = fmaxf(fmaxf(fabsf(value.x - start.x), fabsf(value.y - start.y)), fabsf(value.z - start.z));
  bool has_changed = distance > 1e-4f;
  touch_t touch = {0};
  if (has_changed) touch = ui_touch("reset marker", area);
  if (has_changed) ui_tip(tips[type]);
  if (touch.over) ui_set_cursor(CURSOR_HAND);
  skin_icon(ICON_KEY + type, wb_point(area.origin.x + 8, centre_of(area).y), 17,
            has_changed ? pose_colour(type) : faded(COLOUR_FAINT, 0.55f), touch.hover, touch.press);
  if (!touch.clicked) return;
  pose_set(layer, type, start);
  project_changed("%s %s back", movement_names[type], project_layer_name(layer));
}

// ---- Keyframes ----

static void run_keyframes(wb_rect_t* area)
{
  int count = keys_selected_count();
  key_place_t place = keys_selected(0);
  wb_keyframe_t key = keys_get(place.layer, place.index);
  char title[64];
  snprintf(title, sizeof(title), count == 1 ? "%s KEYFRAME" : "%s KEYFRAMES", count == 1 ? "1" : "");
  if (count > 1) snprintf(title, sizeof(title), "%d KEYFRAMES", count);
  heading(area, title);
  if (count == 1)
  {
    wb_rect_t row = line(area);
    ui_text(cut_left(&row, 84), "Time", COLOUR_QUIET);
    const number_style_t style = {0.05f, 0, wb_sprite_get_animation_length(project.sprite, project.animation),
                                  2, "s"};
    float time = key.time;
    if (ui_number(row, "##time", &time, &style))
    {
      keys_start_move();
      keys_move(time - key.time);
      keys_finish_move();
      project.time = time;
    }
  }
  static const char* const easings[WB_EASING_COUNT] = {
      [WB_EASING_IN_OUT_SINE] = "Ease in out sine",
      [WB_EASING_IN_SINE] = "Ease in sine",
      [WB_EASING_OUT_SINE] = "Ease out sine",
      [WB_EASING_LINEAR] = "Linear",
      [WB_EASING_HOLD] = "Hold",
  };
  const char* shown = easings[key.easing];
  if (!keys_share_easing()) shown = "Different";
  wb_rect_t easing_row = line(area);
  ui_text(cut_left(&easing_row, 84), "Easing", COLOUR_QUIET);
  int chosen = ui_choice(easing_row, "##easing", shown, easings, WB_EASING_COUNT);
  if (chosen >= 0) keys_set_easing(chosen);
  ui_tip("How it moves from here to the next keyframe");
  wb_rect_t row = line(area), left = cut_left(&row, row.size.width / 2);
  if (ui_button(inside(left, 1), ICON_COPY, "Copy", BUTTON_NORMAL)) keys_copy();
  ui_tip("Copy (Ctrl+C). Move to another time and paste (Ctrl+V)");
  if (ui_button(inside(row, 1), ICON_BIN, "Delete", BUTTON_NORMAL)) keys_remove_selected();
}

// ---- Corners ----

static void run_corners(wb_rect_t* area)
{
  heading(area, "CORNERS");
  for (int i = 0; i < 4; i++)
    run_corner(area, i);

  // Offer to join a piece to its parent when their corners touch.
  const int layer = project.layer;
  int parent = wb_layer_get_parent(wb_sprite_layer_at(project.sprite, layer)), waiting = 0;
  for (int i = 0; i < 4 && parent != WB_NO_LAYER; i++)
  {
    wb_corner_t corner = wb_layer_get_corner(wb_sprite_layer_at(project.sprite, layer), i);
    if (corner.follows == WB_NO_LAYER && layout_corners_touch(layer, i, parent)) waiting++;
  }
  if (waiting == 0) return;
  cut_top(area, 4);
  char label[96];
  snprintf(label, sizeof(label), "Join to %s##join", project_layer_name(parent));
  if (ui_button(line(area), ICON_LINK, label, BUTTON_NORMAL)) pieces_join_to_parent(layer);
  ui_tip("Corners that touch the parent's will follow it, so the joint bends without a gap");
}

static void run_bone(wb_rect_t* area)
{
  heading(area, "PICTURE");
  ui_text(cut_top(area, 21), "None. It only moves the layers", COLOUR_QUIET);
  ui_text(cut_top(area, 21), "below it in the list.", COLOUR_QUIET);
  cut_top(area, 4);
  if (!project_has_picture()) return;
  if (ui_button(line(area), ICON_SCISSORS, "Cut one out for it", BUTTON_NORMAL))
  {
    project_set_mode(MODE_CUT);
    cut_start_bone_picture();
  }
  ui_tip("Its picture goes around its pivot, and nothing else moves");
}

static void run_corner(wb_rect_t* area, int corner)
{
  const int layer = project.layer;
  wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  wb_corner_t info = wb_layer_get_corner(self, corner);
  ui_push(corner);
  char number[4];
  snprintf(number, sizeof(number), "%d", corner);
  if (project.mode == MODE_CUT)
  {
    const number_style_t pixels = {1, 0, project_pixels() * fmaxf(project_picture_height(), 1), 1, NULL};
    wb_rect_t row = line(area);
    ui_text(cut_left(&row, 22), number, COLOUR_SELECTED);
    wb_point_t cut[4];
    shape_get_cut(layer, cut);
    wb_point_t place = project_place_to_pixels(cut[corner]);
    wb_rect_t left = cut_left(&row, row.size.width / 2);
    left.size.width -= 4;
    bool changed = ui_number(left, "x", &place.x, &pixels);
    changed = ui_number(row, "y", &place.y, &pixels) || changed;
    if (changed)
    {
      shape_move_cut_corner(layer, corner, project_place_from_pixels(place));
      project_changed("Move a corner of %s", project_layer_name(layer));
    }
  }

  wb_rect_t row = line(area);
  wb_rect_t label = cut_left(&row, 22);
  if (project.mode != MODE_CUT) ui_text(label, number, COLOUR_QUIET);
  ui_text(cut_left(&row, 54), "follows", COLOUR_FAINT);
  bool follows = info.follows != WB_NO_LAYER;
  wb_rect_t half = follows ? cut_right(&row, 52) : wb_rect(0, 0, 0, 0);
  int chosen = choose_layer(row, "follows", follows ? project_layer_name(info.follows) : "Itself", "Itself",
                            layer, false);
  ui_tip("Which layer moves this corner. Following another one makes a joint that bends");
  if (chosen != -2)
  {
    layout_follow(layer, corner, chosen, chosen != WB_NO_LAYER && info.halfway);
    project_changed("Change what a corner follows");
  }
  if (follows)
  {
    cut_left(&half, 4);
    if (ui_button(half, ICON_NONE, info.halfway ? "Half" : "Fully", BUTTON_NORMAL))
    {
      layout_follow(layer, corner, info.follows, !info.halfway);
      project_changed("Change how a corner follows");
    }
    ui_tip(info.halfway ? "Halfway between the two layers. Click to follow fully"
                        : "Follows fully. Click to go halfway between the two");
  }
  ui_pop();
}

// ---- With nothing selected ----

static void run_guide(wb_rect_t* area)
{
  static const char* const guides[3][8] = {
      {"CUT", "Each piece is a layer with four", "corners. Press New piece, then",
       "drag a box around a part or", "click a loose one.", "Drag corners to fit the shape.",
       "Pieces can share corners.", NULL},
      {"LAYOUT", "Put each piece where it goes.", "Every animation starts from", "this.",
       "In the list, drag an arm onto", "the torso to make it move too.", "Then put its pivot (T) on the",
       "shoulder."},
      {"ANIMATE", "Pick a time, click a piece and", "drag it. That makes a keyframe,",
       "and the pose changes smoothly", "from one to the next.", "Press Play to see it.", NULL, NULL}};
  heading(area, guides[project.mode][0]);
  for (int i = 1; i < 8 && guides[project.mode][i] != NULL; i++)
    ui_text(cut_top(area, 21), guides[project.mode][i], COLOUR_QUIET);
  if (wb_sprite_layer_count(project.sprite) > 0 || project_has_picture()) run_sprite(area);
}

static void run_sprite(wb_rect_t* area)
{
  heading(area, "SPRITE");
  wb_rect_t row = line(area);
  ui_text(cut_left(&row, 62), "Picture", COLOUR_QUIET);
  char name[PATH_SIZE], old_name[PATH_SIZE];
  project_get_picture_name(name);
  snprintf(old_name, sizeof(old_name), "%s", name);
  if (ui_text_field(row, "picture name", name, sizeof(name), "None") && strcmp(name, old_name) != 0)
    project_name_picture(name);
  ui_tip("The picture's file, as a path from the folder of the sprite's file");
  if (wb_sprite_layer_count(project.sprite) == 0) return;
  if (project.mode != MODE_CUT) run_frame(area);
  row = line(area);
  ui_text(cut_left(&row, 110), "Saved scale", COLOUR_QUIET);
  const number_style_t style = {0.1f, 0.001f, 100000, 2, NULL};
  if (ui_number(row, "##saved scale", &project.file_scale, &style)) project_changed("Change scale");
  ui_tip("How large a game draws it at first, unless it sets a scale itself");
}

static void run_frame(wb_rect_t* area)
{
  wb_rect_t row = line(area);
  ui_text(cut_left(&row, 62), "Frame", COLOUR_QUIET);
  if (!frame_exists())
  {
    if (ui_button(row, ICON_PLUS, "Add a frame", BUTTON_NORMAL)) frame_add();
    ui_tip("The area that is meant to be seen, and the size of saved pictures");
    return;
  }
  if (ui_icon_button(cut_right(&row, 28), ICON_BIN, "Remove the frame", false))
  {
    frame_remove();
    return;
  }
  row.size.width -= 4;
  const wb_size_t old = wb_sprite_get_frame_size(project.sprite);
  wb_size_t size = old;
  const number_style_t style = {1, 1, 100000, 0, NULL};
  wb_rect_t left = cut_left(&row, row.size.width / 2);
  left.size.width -= 4;
  const bool width_changed = ui_number(left, "##frame width", &size.width, &style);
  ui_tip("Its width in pixels. This moves the right edge. You can also drag any edge on the canvas");
  const bool height_changed = ui_number(row, "##frame height", &size.height, &style);
  ui_tip("Its height in pixels. This moves the bottom edge. You can also drag any edge on the canvas");
  if (width_changed || height_changed) frame_grow(0, 0, size.width - old.width, size.height - old.height);
}

// ---- Helpers ----

static void heading(wb_rect_t* area, const char* text)
{
  cut_top(area, GAP);
  ui_heading(cut_top(area, 22), text);
  cut_top(area, 2);
}

static wb_rect_t line(wb_rect_t* area)
{
  wb_rect_t row = cut_top(area, LINE);
  row.origin.y += 2;
  row.size.height -= 4;
  return row;
}

// Returns a layer, WB_NO_LAYER for none of them, or -2 if nothing was chosen. Those that
// touch this layer in the layout are first, because they are the likely ones.
static int choose_layer(wb_rect_t rect, const char* label, const char* shown, const char* none, int layer,
                        bool is_parent)
{
  if (!ui_choice_is_open(label))
  {
    ui_choice(rect, label, shown, NULL, 0); // clicking this opens it, and the next frame has the layers
    return -2;
  }
  const int most = wb_sprite_layer_count(project.sprite) + 3; // and nothing, with two lines between
  const char** items = malloc(most * sizeof(*items));
  int *layers = malloc(most * sizeof(*layers)), count = 0;
  if (items == NULL || layers == NULL)
  {
    free(items);
    free(layers);
    return -2;
  }
  items[count] = none;
  layers[count++] = WB_NO_LAYER;
  items[count] = "-";
  layers[count++] = -2;
  for (int pass = 0; pass < 2; pass++)
  {
    int first = count;
    for (int i = 0; i < wb_sprite_layer_count(project.sprite); i++)
    {
      bool touches = false;
      for (int corner = 0; corner < 4; corner++)
        touches = touches || layout_corners_touch(layer, corner, i);
      if (i == layer || touches != (pass == 0) || (is_parent && pieces_is_below(i, layer))) continue;
      items[count] = project_layer_name(i);
      layers[count++] = i;
    }
    if (pass == 1 || count == first) continue;
    items[count] = "-";
    layers[count++] = -2;
  }
  int item = ui_choice(rect, label, shown, items, count), chosen = item >= 0 ? layers[item] : -2;
  free(items);
  free(layers);
  return chosen;
}
