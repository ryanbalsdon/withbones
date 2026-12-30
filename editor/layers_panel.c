// The tree of layers
//
// layers_panel_run draws a row for each layer, further in than its parent. Dragging a row
// onto another makes it move with that one. A finger has to hold the row first.

#include <math.h>
#include <stdio.h>
#include "canvas.h"
#include "input.h"
#include "panels.h"
#include "pieces.h"
#include "rect.h"
#include "theme.h"
#include "ui.h"

#define ROW_HEIGHT (ui_is_compact() ? 36 : 25)
enum { HEADING_HEIGHT = 38 };

static int dragged = WB_NO_LAYER; // the row that is being moved
static bool has_moved;
static wb_point_t press;
static int last_selected = WB_NO_LAYER;

static void run_buttons(wb_rect_t area);
static void run_row(wb_rect_t row, int layer, int* target);
static void finish_move(int target, bool is_over_list);
static int depth_of(int layer);

void layers_panel_run(wb_rect_t area)
{
  ui_touch("layers panel", area);
  draw_rect(area, COLOUR_PANEL);
  draw_rect(wb_rect(right_of(area) - 1, area.origin.y, 1, area.size.height), COLOUR_EDGE);
  run_buttons(cut_top(&area, HEADING_HEIGHT));
  int count = wb_sprite_layer_count(project.sprite);
  if (count == 0)
  {
    wb_rect_t words = inside(cut_top(&area, 60), 14);
    ui_text(cut_top(&words, 18), "No pieces yet.", COLOUR_FAINT);
    if (project_has_picture()) ui_text(cut_top(&words, 18), "Cut one from the picture", COLOUR_FAINT);
    last_selected = WB_NO_LAYER;
    return;
  }
  // Something chosen on the main surface may be out of sight here.
  if (project.layer != last_selected && project.layer != WB_NO_LAYER)
    ui_scroll_to("layers", project.layer * ROW_HEIGHT, ROW_HEIGHT);
  last_selected = project.layer;

  int target = WB_NO_LAYER;
  wb_rect_t rows = ui_start_scroll(area, "layers", count * ROW_HEIGHT + 30);
  for (int i = 0; i < count; i++)
  {
    wb_rect_t row = cut_top(&rows, ROW_HEIGHT);
    if (ui_is_in_sight(row)) run_row(row, i, &target);
  }
  ui_finish_scroll();
  if (dragged != WB_NO_LAYER) finish_move(target, rect_contains(area, input.mouse));
}

static void run_buttons(wb_rect_t area)
{
  wb_rect_t heading = area;
  cut_left(&heading, 14);
  ui_heading(heading, "LAYERS");
  cut_right(&area, 6);
  bool is_selected = project.layer != WB_NO_LAYER;
  wb_rect_t bin = inside(cut_right(&area, 32), 2), copy = inside(cut_right(&area, 32), 2);
  if (!is_selected) ui_icon_button_off(bin, ICON_BIN, "Select a layer to delete it");
  if (!is_selected) ui_icon_button_off(copy, ICON_COPY, "Select a layer to duplicate it");
  if (is_selected && ui_icon_button(bin, ICON_BIN, "Delete the layer and everything below it", false))
    pieces_remove();
  if (is_selected && ui_icon_button(copy, ICON_COPY, "Duplicate the layer (Ctrl+D)", false))
    pieces_duplicate();
  wb_rect_t add = inside(cut_right(&area, 32), 2);
  if (ui_icon_button(inside(cut_right(&area, 32), 2), ICON_BONE, "New bone, to move layers together (B)",
                     false))
    pieces_add_bone();
  if (!project_has_picture())
  {
    ui_icon_button_off(add, ICON_PLUS, "Open a picture first");
    return;
  }
  if (ui_icon_button(add, ICON_PLUS, "New piece (N)", cut_is_adding()))
  {
    project_set_mode(MODE_CUT);
    cut_start_new_piece();
  }
}

static void run_row(wb_rect_t row, int layer, int* target)
{
  wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  ui_push(layer);
  char label[WB_NAME_SIZE + 16];
  snprintf(label, sizeof(label), "%s##layer row", wb_layer_get_name(self));
  touch_t touch = ui_touch(label, row);
  bool is_selected = layer == project.layer;
  bool is_hidden = wb_layer_is_hidden(self) && !project_is_bone(layer); // a bone has nothing to hide

  bool can_take = dragged != WB_NO_LAYER && has_moved && layer != dragged && !pieces_is_below(layer, dragged);
  bool is_target = can_take && rect_contains(row, input.mouse);
  if (is_target) *target = layer;
  wb_rect_t plate = wb_rect(row.origin.x + 5, row.origin.y + 1, row.size.width - 12, row.size.height - 2);
  if (is_selected)
    skin_plate(PLATE_FLAT, plate, colour(0x4A5968), 0, 0);
  else if (touch.hover > 0.01f && dragged == WB_NO_LAYER)
    skin_plate(PLATE_FLAT, plate, faded(COLOUR_RAISED, touch.hover * 0.5f), 0, 0);
  if (is_target) skin_plate(PLATE_RING, plate, COLOUR_SELECTED, 0, 0);

  float indent = 16 + fminf(depth_of(layer) * 11, 90);
  wb_rect_t words =
      wb_rect(row.origin.x + indent, row.origin.y, row.size.width - indent - 36, row.size.height);
  if (is_selected)
    draw_rect(wb_rect(plate.origin.x + 3, row.origin.y + 7, 3, row.size.height - 14), COLOUR_SELECTED);
  ui_text(words, wb_layer_get_name(self),
          is_hidden     ? COLOUR_FAINT
          : is_selected ? COLOUR_TEXT
                        : mixed(COLOUR_QUIET, COLOUR_TEXT, 0.6f));

  if (touch.pressed)
  {
    project_select(layer);
    last_selected = layer;
    dragged = input.is_touch ? WB_NO_LAYER : layer; // a finger scrolls, until it stays in place
    has_moved = false;
    press = input.mouse;
  }
  if (touch.held && dragged == WB_NO_LAYER && ui_is_long_press())
  {
    dragged = layer;
    has_moved = true; // so that it shows that the row was picked up
  }
  if (touch.double_clicked) ui_focus("layer name");

  wb_rect_t eye = wb_rect(right_of(row) - 36, row.origin.y, 26, row.size.height);
  if (project_is_bone(layer))
    skin_icon(ICON_BONE, centre_of(eye), 18, is_selected ? COLOUR_TEXT : COLOUR_FAINT, 0, 0);
  else if (is_hidden || touch.hover > 0.05f || is_selected || rect_contains(eye, input.mouse))
  {
    if (ui_icon_button(eye, is_hidden ? ICON_EYE_SHUT : ICON_EYE,
                       is_hidden ? "Hidden. Show it##eye" : "Shown. Hide it##eye", false))
    {
      wb_layer_set_hidden(self, !is_hidden);
      project_changed(is_hidden ? "Show %s" : "Hide %s", wb_layer_get_name(self));
    }
  }
  ui_pop();
}

static void finish_move(int target, bool is_over_list)
{
  if (fabsf(input.mouse.y - press.y) > 6) has_moved = true;
  if (has_moved)
  {
    char note[96];
    const char* name = project_layer_name(dragged);
    if (target != WB_NO_LAYER)
      snprintf(note, sizeof(note), "%s moves with %s", name, project_layer_name(target));
    else
      snprintf(note, sizeof(note), is_over_list ? "Drop on another layer" : "%s", name);
    wb_rect_t rect = wb_rect(input.mouse.x + 14, input.mouse.y - 30, text_width(FONT_SMALL, note) + 16, 22);
    skin_plate(PLATE_FLAT, rect, COLOUR_CREAM, 0, 0);
    draw_text_in(FONT_SMALL, note, rect, ALIGN_CENTRE, colour(0x2A2118));
  }
  if (input.down) return;
  if (has_moved && target != WB_NO_LAYER) pieces_set_parent(dragged, target);
  dragged = WB_NO_LAYER;
}

static int depth_of(int layer)
{
  int depth = 0;
  while ((layer = wb_layer_get_parent(wb_sprite_layer_at(project.sprite, layer))) != WB_NO_LAYER)
    depth++;
  return depth;
}
