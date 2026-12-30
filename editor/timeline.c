// The timeline
//
// timeline_run has a bar of controls along the top. Below it is a ruler, and then a row for
// each layer with a marker for each keyframe. The selected layer has a lane for each kind
// of movement, and the first row gathers up the keyframes of every layer.
//
// Clicking a marker goes to its time and selects its layer and tool, so that dragging in the
// main surface changes that keyframe. Dragging it moves it in time.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../src/include/storage.h"
#include "canvas.h"
#include "geometry.h"
#include "input.h"
#include "keys.h"
#include "panels.h"
#include "pose.h"
#include "rect.h"
#include "theme.h"
#include "ui.h"

enum { BAR_HEIGHT = 42, RULER_HEIGHT = 24 };
#define ROW_HEIGHT (ui_is_compact() ? 32 : 23)
#define LANE_HEIGHT (ui_is_compact() ? 32 : 21)
#define NAMES_WIDTH (ui_is_compact() ? 104 : LAYERS_WIDTH)
enum { ALL_LAYERS = -2, NO_LANE = -1 };

typedef struct {
  int layer;    // or ALL_LAYERS
  int lane;     // a kind of movement, or NO_LANE for all of them
  float middle; // of its height, on the screen
} row_t;
WB_DEFINE_ARRAY(row_list, row_t)

// The lanes are in the order of the tools. Alpha has none.
static const wb_keyframe_type_t lanes[WB_KEYFRAME_TYPE_COUNT] = {
    WB_KEYFRAME_TYPE_TRANSLATION, WB_KEYFRAME_TYPE_ROTATION, WB_KEYFRAME_TYPE_SCALE, WB_KEYFRAME_TYPE_PIVOT,
    WB_KEYFRAME_TYPE_ALPHA};
static const float snap = 0.05f; // in seconds

static float first_time, points_per_second;
static float zoom;      // points per second that someone chose, or zero to fit the whole animation
static wb_rect_t times; // the area that has times across it
static float length;

static enum { DRAG_NOTHING, DRAG_KEYS, DRAG_BOX } drag;
static bool has_moved;
static wb_point_t press;
static float pressed_time;
static key_place_t pressed_key;
static float box_top; // where the box started, from the top of the rows. They may scroll

static char new_name[WB_NAME_SIZE];
static bool is_renaming;

static void run_bar(wb_rect_t area);
static void run_compact_bar(wb_rect_t area);
static void run_animations(wb_rect_t area);
static void run_ruler(wb_rect_t area);
static void run_rows(wb_rect_t area);
static bool is_in_sight(row_t row);
static void draw_row(row_t row, wb_rect_t names);
static void draw_markers(row_t row, key_place_t hovered);
static bool find_marker(const row_t* rows, int count, key_place_t* found);
static void press_marker(key_place_t place, bool is_summary);
static void continue_drag(const row_t* rows, int count, float top);
static float place_marker(row_t row, const wb_keyframe_t* keys, int count, int index);
static int rows_below(int layer);
static float x_of(float time);
static float time_at(float x);
static float snapped(float time);

void timeline_run(wb_rect_t area, float seconds)
{
  ui_touch("timeline", area);
  draw_rect(area, COLOUR_PANEL);
  draw_rect(wb_rect(area.origin.x, top_of(area) - 1, area.size.width, 1), COLOUR_EDGE);
  length = wb_sprite_get_animation_length(project.sprite, project.animation);
  if (project.is_playing && length > 0)
  {
    project.time += seconds;
    if (project.time > length && wb_sprite_is_animation_looping(project.sprite, project.animation))
      project.time = fmodf(project.time, length);
    if (project.time > length)
    {
      project.time = length;
      project.is_playing = false;
    }
  }
  if (ui_is_compact())
    run_compact_bar(cut_top(&area, 2 * BAR_HEIGHT));
  else
    run_bar(cut_top(&area, BAR_HEIGHT));
  if (project.animation[0] == '\0')
  {
    draw_text_in(FONT_BODY, "There are no animations yet. Press New to start one", area, ALIGN_CENTRE,
                 COLOUR_QUIET);
    return;
  }

  times = area;
  cut_left(&times, NAMES_WIDTH);
  cut_right(&times, 10);
  float fitted = (times.size.width - 60) / fmaxf(length, 0.05f);
  if (zoom < fitted) first_time = 0;
  points_per_second = fmaxf(zoom, fitted);
  // Hold Control and scroll to look closer. The rows scroll up and down by themselves, but
  // leave the rest to this.
  bool over_ruler = ui_takes_scroll("timeline zoom", area);
  bool over_rows = ui_takes_scroll("timeline rows", area);
  if (over_ruler || over_rows)
  {
    float under = time_at(input.mouse.x);
    if (input.control && input.scrolled.y != 0)
    {
      zoom = fminf(points_per_second * powf(1.15f, input.scrolled.y), 4000);
      if (zoom < fitted) zoom = 0;
      points_per_second = fmaxf(zoom, fitted);
      first_time += under - time_at(input.mouse.x);
    }
    first_time = fmaxf(first_time - input.scrolled.x * 40 / points_per_second, 0);
  }
  first_time = fminf(first_time, length);

  wb_rect_t ruler = cut_top(&area, RULER_HEIGHT);
  run_rows(area);
  run_ruler(ruler);

  // The line at the current time.
  if (project.time >= first_time - 0.001f)
  {
    float x = x_of(project.time);
    draw_line(wb_point(x, area.origin.y), wb_point(x, ruler.origin.y + 8), 2, COLOUR_ACCENT);
    skin_icon(ICON_FLAG, wb_point(x, ruler.origin.y + 10), 24, COLOUR_ACCENT, 0, 0);
  }
}

// ---- The controls ----

static void run_bar(wb_rect_t area)
{
  cut_left(&area, 10);
  cut_right(&area, 10);
  area.origin.y += 6;
  area.size.height -= 12;
  if (project.animation[0] != '\0')
  {
    if (ui_icon_button(cut_left(&area, 30), ICON_TO_START, "Go to the start (Home)", false)) project.time = 0;
    if (ui_icon_button(cut_left(&area, 30), ICON_PREVIOUS, "The keyframe before (,)", false))
      project.time = keys_next_time(project.time, -1);
    if (ui_icon_button(cut_left(&area, 36), project.is_playing ? ICON_PAUSE : ICON_PLAY,
                       project.is_playing ? "Pause (Space)##play" : "Play (Space)##play", project.is_playing))
      project_play_or_pause();
    if (ui_icon_button(cut_left(&area, 30), ICON_NEXT, "The next keyframe (.)", false))
      project.time = keys_next_time(project.time, 1);
    if (ui_icon_button(cut_left(&area, 30), ICON_TO_END, "Go to the end (End)", false)) project.time = length;
    char time[32];
    snprintf(time, sizeof(time), "%.2f s", project.time);
    draw_text_in(FONT_BODY, time, cut_left(&area, 60), ALIGN_CENTRE, COLOUR_TEXT);

    wb_rect_t ghosts = cut_right(&area, 32);
    if (ui_icon_button(ghosts, ICON_GHOSTS, "Show the poses just before and after (G)", project.shows_ghosts))
      project.shows_ghosts = !project.shows_ghosts;
    cut_right(&area, 8);
    bool loops = wb_sprite_is_animation_looping(project.sprite, project.animation);
    if (ui_icon_button(cut_right(&area, 32), ICON_LOOP,
                       loops ? "Repeats. Press to make it play once##loops"
                             : "Plays once. Press to make it repeat##loops",
                       loops))
    {
      wb_sprite_set_animation_looping(project.sprite, project.animation, !loops);
      project_changed("Change repeating");
    }
    cut_right(&area, 8);
    const number_style_t style = {0.05f, 0.05f, 600, 2, "s"};
    if (ui_number(cut_right(&area, 122), "Length", &length, &style)) keys_set_length(length);
    length = wb_sprite_get_animation_length(project.sprite, project.animation);
    cut_right(&area, 10);
  }
  else
  {
    cut_left(&area, NAMES_WIDTH - 10);
  }
  run_animations(area);
}

// Two rows: which animation, and then playing it.
static void run_compact_bar(wb_rect_t area)
{
  wb_rect_t row = inside(cut_top(&area, BAR_HEIGHT), 3);
  if (project.animation[0] != '\0')
  {
    const number_style_t style = {0.05f, 0.05f, 600, 2, "s"};
    if (ui_number(cut_right(&row, 118), "Length", &length, &style)) keys_set_length(length);
    length = wb_sprite_get_animation_length(project.sprite, project.animation);
    cut_right(&row, 6);
  }
  run_animations(row);
  if (project.animation[0] == '\0') return;
  row = inside(cut_top(&area, BAR_HEIGHT), 1);
  float wide = fminf(row.size.width / 8, 48);
  if (ui_icon_button(cut_left(&row, wide), ICON_TO_START, "To the start", false)) project.time = 0;
  if (ui_icon_button(cut_left(&row, wide), ICON_PREVIOUS, "Before", false))
    project.time = keys_next_time(project.time, -1);
  if (ui_icon_button(cut_left(&row, wide), project.is_playing ? ICON_PAUSE : ICON_PLAY, "Play##play",
                     project.is_playing))
    project_play_or_pause();
  if (ui_icon_button(cut_left(&row, wide), ICON_NEXT, "After", false))
    project.time = keys_next_time(project.time, 1);
  char time[32];
  snprintf(time, sizeof(time), "%.2f s", project.time);
  draw_text_in(FONT_BODY, time, cut_left(&row, 60), ALIGN_CENTRE, COLOUR_TEXT);
  if (ui_icon_button(cut_right(&row, wide), ICON_GHOSTS, "Ghosts", project.shows_ghosts))
    project.shows_ghosts = !project.shows_ghosts;
  bool loops = wb_sprite_is_animation_looping(project.sprite, project.animation);
  if (ui_icon_button(cut_right(&row, wide), ICON_LOOP, "Repeat", loops))
  {
    wb_sprite_set_animation_looping(project.sprite, project.animation, !loops);
    project_changed("Change repeating");
  }
}

static void run_animations(wb_rect_t area)
{
  enum { MOST = 64 };
  const char* names[MOST];
  int count = 0, current = -1;
  float width = 0;
  for (int i = 0; i < wb_sprite_animation_count(project.sprite) && count < MOST; i++)
  {
    const char* name = wb_sprite_animation_name(project.sprite, i);
    if (strcmp(name, project.animation) == 0) current = count;
    width += text_width(FONT_BODY, name) + 28;
    names[count++] = name;
  }

  const char* chosen = NULL;
  if (is_renaming)
  {
    wb_rect_t field = cut_left(&area, 180);
    if (ui_text_field(field, "animation name", new_name, sizeof(new_name), "Name"))
      keys_rename_animation(new_name);
    is_renaming = ui_is_busy();
  }
  else if (width + 110 < area.size.width)
  {
    for (int i = 0; i < count; i++)
    {
      wb_rect_t tab = cut_left(&area, text_width(FONT_BODY, names[i]) + 24);
      cut_left(&area, 4);
      char label[WB_NAME_SIZE + 16];
      snprintf(label, sizeof(label), "%s##animation", names[i]);
      if (ui_button(tab, ICON_NONE, label, i == current ? BUTTON_BRIGHT : BUTTON_NORMAL)) chosen = names[i];
    }
  }
  else if (count > 0)
  {
    int choice = ui_choice(cut_left(&area, fminf(180, area.size.width - 110)), "animations",
                           project.animation, names, count);
    if (choice >= 0) chosen = names[choice];
    cut_left(&area, 4);
  }
  if (chosen != NULL)
  {
    project_select_animation(chosen);
    return;
  }

  if (project.animation[0] != '\0')
  {
    static const char* const items[] = {"Rename", "Duplicate", "Make the end match the start", "-", "Delete"};
    int choice = ui_menu_button(cut_left(&area, 30), ICON_MORE, "Rename, duplicate or delete", items, 5);
    if (choice == 0) timeline_rename();
    if (choice == 1) keys_duplicate_animation();
    if (choice == 1) timeline_rename();
    if (choice == 2) keys_match_ends();
    if (choice == 4) keys_remove_animation();
    cut_left(&area, 4);
  }
  wb_rect_t add = cut_left(&area, 74);
  if (wb_sprite_layer_count(project.sprite) == 0)
  {
    ui_button_off(add, ICON_PLUS, "New##animation");
  }
  else if (ui_button(add, ICON_PLUS, "New##animation",
                     project.animation[0] == '\0' ? BUTTON_BRIGHT : BUTTON_NORMAL))
  {
    keys_add_animation();
    timeline_rename();
  }
}

void timeline_rename(void)
{
  if (project.animation[0] == '\0') return;
  snprintf(new_name, sizeof(new_name), "%s", project.animation);
  is_renaming = true;
  ui_focus("animation name");
}

// ---- The ruler ----

static void run_ruler(wb_rect_t area)
{
  draw_rect(area, colour(0x1F272F));
  wb_rect_t numbers = wb_rect(times.origin.x - 8, area.origin.y, times.size.width + 18, area.size.height);
  touch_t touch = ui_touch("ruler", numbers);
  touch_t end = ui_touch("end of the animation",
                         rect_around(wb_point(x_of(length), centre_of(area).y), 14, area.size.height));
  ui_tip("Drag to change the length");
  if (end.held && input.moved.x != 0) keys_set_length(snapped(time_at(input.mouse.x)));
  if (touch.held && !end.held)
  {
    project.is_playing = false;
    project.time = fminf(fmaxf(snapped(time_at(input.mouse.x)), 0), length);
  }
  if (touch.over || end.over || end.held) ui_set_cursor(CURSOR_SIDEWAYS);

  // Numbers as close together as they can be read.
  static const float gaps[] = {0.05f, 0.1f, 0.2f, 0.5f, 1, 2, 5, 10, 30, 60, 120};
  int gap = 0;
  while (gap < 10 && gaps[gap] * points_per_second < 44)
    gap++;
  wb_rect_t clip = draw_clip(numbers);
  for (int i = first_time / gaps[gap]; i * gaps[gap] <= length + 0.001f; i++)
  {
    float x = x_of(i * gaps[gap]);
    char number[16];
    snprintf(number, sizeof(number), "%.4g", i * gaps[gap]);
    draw_rect(wb_rect(x, area.origin.y, 1, 5), COLOUR_FAINT);
    draw_text_in(FONT_SMALL, number, wb_rect(x - 20, area.origin.y + 3, 40, 20), ALIGN_CENTRE, COLOUR_QUIET);
  }
  float x = x_of(length);
  draw_rect(wb_rect(x - 1.5f, area.origin.y, 3, area.size.height),
            mixed(COLOUR_CREAM, COLOUR_TEXT, end.hover));
  draw_rect(wb_rect(x - 6, area.origin.y, 6, 3), COLOUR_CREAM);
  draw_rect(wb_rect(x - 6, top_of(area) - 3, 6, 3), COLOUR_CREAM);
  draw_restore_clip(clip);
}

// ---- The rows ----

static void run_rows(wb_rect_t area)
{
  static row_list_t list; // kept from one frame to the next, so that it seldom needs more memory
  static int last_layer = WB_NO_LAYER;
  const int layers = wb_sprite_layer_count(project.sprite);
  row_list_shrink_to(&list, 0);
  if (!row_list_reserve(&list, 1 + layers + WB_KEYFRAME_TYPE_COUNT)) return;
  float height = (layers + 1) * ROW_HEIGHT + rows_below(layers) * LANE_HEIGHT + 8;
  if (project.layer != last_layer && project.layer != WB_NO_LAYER)
    ui_scroll_to("timeline rows", (project.layer + 1) * ROW_HEIGHT,
                 ROW_HEIGHT + WB_KEYFRAME_TYPE_COUNT * LANE_HEIGHT);
  last_layer = project.layer;

  wb_rect_t content = ui_start_scroll(area, "timeline rows", height);
  const float top = top_of(content);
  float y = top;
  row_list_add(&list, (row_t){ALL_LAYERS, NO_LANE, y - ROW_HEIGHT / 2.0f});
  y -= ROW_HEIGHT;
  for (int layer = 0; layer < layers; layer++)
  {
    row_list_add(&list, (row_t){layer, NO_LANE, y - ROW_HEIGHT / 2.0f});
    y -= ROW_HEIGHT;
    for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT && layer == project.layer; i++)
    {
      row_list_add(&list, (row_t){layer, lanes[i], y - LANE_HEIGHT / 2.0f});
      y -= LANE_HEIGHT;
    }
  }
  const row_t* rows = row_list_at(&list, 0);
  const int count = row_list_count(&list);

  wb_rect_t whole = wb_rect(times.origin.x - 8, area.origin.y, times.size.width + 8, area.size.height);
  touch_t touch = ui_touch("keyframes", whole);
  key_place_t hovered = {WB_NO_LAYER, -1};
  bool is_over = touch.over && find_marker(rows, count, &hovered);
  bool is_summary = is_over && input.mouse.y > top - ROW_HEIGHT;
  if (is_over) ui_set_cursor(CURSOR_HAND);
  if (touch.pressed)
  {
    press = input.mouse;
    box_top = top - press.y;
    has_moved = false;
    drag = is_over ? DRAG_KEYS : DRAG_BOX;
    if (is_over) press_marker(hovered, is_summary);
  }
  if (touch.double_clicked && !is_over)
  {
    // Add a keyframe where there is none, with the pose that is already there.
    for (int i = 0; i < count; i++)
    {
      if (rows[i].lane == NO_LANE || fabsf(rows[i].middle - input.mouse.y) > LANE_HEIGHT / 2.0f) continue;
      project.time = fminf(fmaxf(snapped(time_at(input.mouse.x)), 0), length);
      pose_choose_tool(rows[i].lane);
      keys_set_pose(rows[i].layer, rows[i].lane, keys_get_pose(rows[i].layer, rows[i].lane));
      project_changed("Add keyframe");
    }
  }
  if (touch.held) continue_drag(rows, count, top);

  wb_rect_t names = wb_rect(area.origin.x, area.origin.y, NAMES_WIDTH - 10, area.size.height);
  for (int i = 0; i < count; i++)
    if (is_in_sight(rows[i])) draw_row(rows[i], names);
  // Nothing plays after the end.
  float end = x_of(length);
  draw_rect(wb_rect(end, area.origin.y, fmaxf(right_of(area) - end, 0), area.size.height),
            faded(COLOUR_EDGE, 0.45f));
  wb_rect_t clip = draw_clip(whole);
  for (int i = 0; i < count; i++)
    if (is_in_sight(rows[i])) draw_markers(rows[i], hovered);
  if (drag == DRAG_BOX && touch.held && has_moved)
  {
    float start = top - box_top;
    wb_rect_t box = wb_rect(fminf(press.x, input.mouse.x), fminf(start, input.mouse.y),
                            fabsf(input.mouse.x - press.x), fabsf(input.mouse.y - start));
    draw_rect(box, faded(COLOUR_SELECTED, 0.18f));
  }
  draw_restore_clip(clip);
  if (touch.released && drag == DRAG_KEYS && has_moved) keys_finish_move();
  if (!touch.held || touch.released) drag = DRAG_NOTHING;
  ui_finish_scroll();
}

// Most rows of a large sprite are scrolled out of sight.
static bool is_in_sight(row_t row)
{
  return ui_is_in_sight(rect_around(wb_point(times.origin.x, row.middle), ROW_HEIGHT, ROW_HEIGHT));
}

static void draw_row(row_t row, wb_rect_t names)
{
  float height = row.lane == NO_LANE ? ROW_HEIGHT : LANE_HEIGHT;
  float bottom = row.middle - height / 2;
  wb_rect_t whole = wb_rect(names.origin.x, bottom, right_of(times) + 10 - names.origin.x, height);
  bool is_selected = row.layer == project.layer && row.layer >= 0;
  if (row.layer == ALL_LAYERS) draw_rect(whole, colour(0x2F3A44));
  if (is_selected) draw_rect(whole, row.lane == NO_LANE ? colour(0x42505D) : colour(0x2E3943));
  draw_rect(wb_rect(whole.origin.x, bottom, whole.size.width, 1), faded(COLOUR_EDGE, 0.55f));

  wb_rect_t words = wb_rect(names.origin.x + 14, bottom, names.size.width - 18, height);
  if (row.layer == ALL_LAYERS)
  {
    ui_text(words, "All layers", COLOUR_QUIET);
    return;
  }
  if (row.lane != NO_LANE)
  {
    draw_text_in(FONT_SMALL, movement_names[row.lane], words, ALIGN_RIGHT, pose_colour(row.lane));
    return;
  }
  ui_push(row.layer);
  char label[WB_NAME_SIZE + 16];
  snprintf(label, sizeof(label), "%s##timeline row", project_layer_name(row.layer));
  touch_t touch = ui_touch(label, wb_rect(names.origin.x, bottom, names.size.width, height));
  ui_text(words, project_layer_name(row.layer),
          is_selected ? COLOUR_TEXT : mixed(COLOUR_QUIET, COLOUR_TEXT, touch.hover));
  if (touch.pressed) project_select(row.layer);
  ui_pop();
}

static void draw_markers(row_t row, key_place_t hovered)
{
  int first = row.layer == ALL_LAYERS ? 0 : row.layer;
  int last = row.layer == ALL_LAYERS ? wb_sprite_layer_count(project.sprite) - 1 : row.layer;
  for (int layer = first; layer <= last; layer++)
  {
    int count;
    const wb_keyframe_t* keys = keys_list(layer, &count);
    for (int i = 0; i < count; i++)
    {
      wb_keyframe_t key = keys[i];
      if (row.lane != NO_LANE && key.type != row.lane) continue;
      if (key.time < first_time - 0.2f || key.type < 0 || key.type >= WB_KEYFRAME_TYPE_COUNT) continue;
      wb_point_t place = wb_point(x_of(key.time), place_marker(row, keys, count, i));
      bool is_selected = keys_is_selected(layer, i);
      if (row.layer == ALL_LAYERS)
      {
        skin_icon(ICON_KEY, place, 19, is_selected ? COLOUR_TEXT : COLOUR_QUIET, 0, 0);
        continue;
      }
      float size = row.lane != NO_LANE ? 25 : 20;
      bool is_hovered = hovered.layer == layer && hovered.index == i;
      if (is_selected) skin_icon(ICON_KEY + key.type, place, size + 14, COLOUR_TEXT, is_hovered, 0);
      skin_icon(ICON_KEY + key.type, place, size, pose_colour(key.type), is_hovered, 0);
    }
  }
}

// How high to draw a marker. Those at the same time in one row are spread out.
static float place_marker(row_t row, const wb_keyframe_t* keys, int count, int index)
{
  if (row.lane != NO_LANE || row.layer == ALL_LAYERS) return row.middle;
  bool is_there[WB_KEYFRAME_TYPE_COUNT] = {0};
  for (int i = 0; i < count; i++)
  {
    bool is_known = keys[i].type >= 0 && keys[i].type < WB_KEYFRAME_TYPE_COUNT;
    if (is_known && fabsf(keys[i].time - keys[index].time) < 0.004f) is_there[keys[i].type] = true;
  }
  int markers = 0, place = 0;
  for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++)
  {
    if ((int)lanes[i] == keys[index].type) place = markers;
    if (is_there[lanes[i]]) markers++;
  }
  return row.middle + ((markers - 1) / 2.0f - place) * 5;
}

// ---- Use the markers ----

static bool find_marker(const row_t* rows, int count, key_place_t* found)
{
  const float reach = 9 * input.reach;
  float best = reach;
  for (int i = 0; i < count; i++)
  {
    if (fabsf(rows[i].middle - input.mouse.y) > ROW_HEIGHT / 2.0f) continue;
    int first = rows[i].layer == ALL_LAYERS ? 0 : rows[i].layer;
    int last = rows[i].layer == ALL_LAYERS ? wb_sprite_layer_count(project.sprite) - 1 : rows[i].layer;
    for (int layer = first; layer <= last; layer++)
    {
      int key_count;
      const wb_keyframe_t* keys = keys_list(layer, &key_count);
      for (int j = 0; j < key_count; j++)
      {
        wb_keyframe_t key = keys[j];
        if (rows[i].lane != NO_LANE && key.type != rows[i].lane) continue;
        float height = place_marker(rows[i], keys, key_count, j);
        float distance = hypotf(x_of(key.time) - input.mouse.x, (height - input.mouse.y) * 0.6f);
        if (distance >= best) continue;
        best = distance;
        *found = (key_place_t){layer, j};
      }
    }
  }
  return best < reach;
}

// One in the first row stands for every keyframe at its time.
static void press_marker(key_place_t place, bool is_summary)
{
  wb_keyframe_t key = keys_get(place.layer, place.index);
  bool was_selected = keys_is_selected(place.layer, place.index);
  if (!was_selected && !input.shift) keys_forget_selection();
  if (was_selected && input.shift && !is_summary)
    keys_unselect(place.layer, place.index);
  else
    keys_select(place.layer, place.index);
  for (int layer = 0; layer < wb_sprite_layer_count(project.sprite) && is_summary; layer++)
  {
    int count;
    const wb_keyframe_t* keys = keys_list(layer, &count);
    for (int i = 0; i < count; i++)
      if (fabsf(keys[i].time - key.time) < 0.004f) keys_select(layer, i);
  }
  if (!is_summary) project_select(place.layer);
  if (!is_summary) pose_choose_tool(key.type);
  project.is_playing = false;
  project.time = key.time;
  pressed_key = place;
  pressed_time = key.time;
  keys_start_move();
}

static void continue_drag(const row_t* rows, int count, float top)
{
  if (distance_between(press, input.mouse) > 4) has_moved = true;
  if (drag == DRAG_KEYS && has_moved)
  {
    keys_move(snapped(pressed_time + (input.mouse.x - press.x) / points_per_second) - pressed_time);
    project.time = keys_get(pressed_key.layer, pressed_key.index).time;
  }
  if (drag != DRAG_BOX) return;
  if (!has_moved)
  {
    // Only a click, so far. It lets go of the keyframes and picks the row.
    if (!input.shift) keys_forget_selection();
    for (int i = 0; i < count && input.released; i++)
      if (rows[i].layer >= 0 && fabsf(rows[i].middle - input.mouse.y) < ROW_HEIGHT / 2.0f)
        project_select(rows[i].layer);
    return;
  }
  if (!input.shift) keys_forget_selection();
  float left = fminf(press.x, input.mouse.x), right = fmaxf(press.x, input.mouse.x);
  float low = fminf(top - box_top, input.mouse.y), high = fmaxf(top - box_top, input.mouse.y);
  for (int i = 0; i < count; i++)
  {
    if (rows[i].layer == ALL_LAYERS) continue;
    int key_count;
    const wb_keyframe_t* keys = keys_list(rows[i].layer, &key_count);
    for (int j = 0; j < key_count; j++)
    {
      wb_keyframe_t key = keys[j];
      if (rows[i].lane != NO_LANE && key.type != rows[i].lane) continue;
      float x = x_of(key.time), y = place_marker(rows[i], keys, key_count, j);
      if (x >= left && x <= right && y >= low && y <= high) keys_select(rows[i].layer, j);
    }
  }
}

float timeline_x(float time)
{
  return x_of(time);
}

// ---- Helpers ----

static int rows_below(int layer)
{
  return project.layer != WB_NO_LAYER && project.layer < layer ? WB_KEYFRAME_TYPE_COUNT : 0;
}

static float x_of(float time)
{
  return times.origin.x + 8 + (time - first_time) * points_per_second;
}

static float time_at(float x)
{
  return first_time + (x - times.origin.x - 8) / points_per_second;
}

// Hold Alt for any time at all.
static float snapped(float time)
{
  if (input.alt) return time;
  return roundf(time / snap) * snap;
}
