// The bar along the top: files, undo and the three modes.

#include <math.h>
#include <stdio.h>
#include "canvas.h"
#include "dialogs.h"
#include "input.h"
#include "panels.h"
#include "project.h"
#include "rect.h"
#include "theme.h"
#include "ui.h"

enum { MODES_WIDTH = 344 };

static void run_modes(wb_rect_t area);
static void run_compact(wb_rect_t area);

void top_bar_run(wb_rect_t area)
{
  ui_touch("top bar", area);
  draw_rect(area, COLOUR_PANEL);
  draw_rect(wb_rect(area.origin.x, area.origin.y, area.size.width, 1), COLOUR_EDGE);
  if (ui_is_compact())
  {
    run_compact(area);
    return;
  }
  wb_rect_t whole = area;
  cut_left(&area, 14);
  wb_rect_t brand = cut_left(&area, 190);
  draw_text(FONT_BRAND, "WithBones", wb_point(brand.origin.x, brand.origin.y + 13), COLOUR_CREAM);

  const float height = 32, margin = (TOP_BAR_HEIGHT - height) / 2;
  area.origin.y += margin;
  area.size.height = height;
  if (ui_icon_button(cut_left(&area, 34), ICON_PLUS, "New sprite (Ctrl+N)", false)) dialogs_new();
  if (ui_icon_button(cut_left(&area, 34), ICON_FOLDER, "Open a picture or sprite (Ctrl+O)", false))
    dialogs_open();
  bool can_save = wb_sprite_layer_count(project.sprite) > 0;
  wb_rect_t save = cut_left(&area, 34);
  if (!can_save) ui_icon_button_off(save, ICON_DISK, "Nothing to save yet");
  if (can_save && ui_icon_button(save, ICON_DISK, "Save (Ctrl+S)", false)) dialogs_save(false);
  cut_left(&area, 12);

  char tip[128];
  wb_rect_t undo = cut_left(&area, 34), redo = cut_left(&area, 34);
  snprintf(tip, sizeof(tip), "Undo: %s (Ctrl+Z)##undo", project_undo_name());
  if (project_undo_name() == NULL)
    ui_icon_button_off(undo, ICON_UNDO, "Nothing to undo");
  else if (ui_icon_button(undo, ICON_UNDO, tip, false))
    project_undo();
  snprintf(tip, sizeof(tip), "Redo: %s (Ctrl+Shift+Z)##redo", project_redo_name());
  if (project_redo_name() == NULL)
    ui_icon_button_off(redo, ICON_REDO, "Nothing to redo");
  else if (ui_icon_button(redo, ICON_REDO, tip, false))
    project_redo();

  // In the middle, unless a narrow window has no room there.
  float start = fmaxf(centre_of(whole).x - MODES_WIDTH / 2.0f, area.origin.x + 12);
  run_modes(wb_rect(start, whole.origin.y, MODES_WIDTH, whole.size.height));

  cut_right(&area, 10);
  if (ui_icon_button(cut_right(&area, 34), ICON_HELP, "Help and shortcuts (F1)", false)) dialogs_help();
  wb_rect_t name = cut_right(&area, 230);
  cut_right(&name, 10);
  const char* file = project.path[0] != '\0' ? file_name(project.path) : "Not saved yet";
  char shown[300];
  snprintf(shown, sizeof(shown), "%s%s", file, project_has_unsaved_changes() ? " •" : "");
  if (project_has_picture() || can_save) draw_text_in(FONT_SMALL, shown, name, ALIGN_RIGHT, COLOUR_QUIET);
}

// Everything but the name, in the width of a phone.
static void run_compact(wb_rect_t area)
{
  const float wide = fminf((area.size.width - 8) / 9, 48);
  bool can_save = wb_sprite_layer_count(project.sprite) > 0;
  if (ui_icon_button(cut_left(&area, wide), ICON_PLUS, "New", false)) dialogs_new();
  if (ui_icon_button(cut_left(&area, wide), ICON_FOLDER, "Open", false)) dialogs_open();
  wb_rect_t save = cut_left(&area, wide);
  if (!can_save) ui_icon_button_off(save, ICON_DISK, "Save");
  if (can_save && ui_icon_button(save, ICON_DISK, "Save", false)) dialogs_save(false);
  if (ui_icon_button(cut_right(&area, wide), ICON_HELP, "Help", false)) dialogs_help();
  wb_rect_t redo = cut_right(&area, wide), undo = cut_right(&area, wide);
  if (project_undo_name() == NULL)
    ui_icon_button_off(undo, ICON_UNDO, "Undo");
  else if (ui_icon_button(undo, ICON_UNDO, "Undo", false))
    project_undo();
  if (project_redo_name() == NULL)
    ui_icon_button_off(redo, ICON_REDO, "Redo");
  else if (ui_icon_button(redo, ICON_REDO, "Redo", false))
    project_redo();
  static const icon_t icons[3] = {ICON_SCISSORS, ICON_FIGURE, ICON_FILM};
  static const char* const names[3] = {"Cut", "Layout", "Animate"};
  wb_rect_t bar = rect_around(centre_of(area), 3 * wide + 8, 40);
  skin_plate(PLATE_INSET, bar, COLOUR_FIELD, 0, 0);
  bar = inside(bar, 4);
  for (int i = 0; i < 3; i++)
    if (ui_icon_button(cut_left(&bar, wide), icons[i], names[i], project.mode == (editor_mode_t)i))
      project_set_mode(i);
}

// They are in the order that a sprite is made.
static void run_modes(wb_rect_t area)
{
  static const struct {
    const char* name;
    const char* tip;
    icon_t icon;
  } modes[3] = {{"Cut", "Choose the pieces of the picture (1)", ICON_SCISSORS},
                {"Layout", "Put the pieces where they go (2)", ICON_FIGURE},
                {"Animate", "Move them over time (3)", ICON_FILM}};
  static float slide;
  const float width = (MODES_WIDTH - 8) / 3.0f;
  wb_rect_t bar = rect_around(centre_of(area), MODES_WIDTH, 36);
  skin_plate(PLATE_INSET, bar, COLOUR_FIELD, 0, 0);
  slide += (project.mode - slide) * 0.3f;
  skin_plate(PLATE_RAISED, wb_rect(bar.origin.x + 4 + slide * width, bar.origin.y + 4, width, 28),
             COLOUR_ACCENT, 0, 0);
  for (int i = 0; i < 3; i++)
  {
    wb_rect_t button = wb_rect(bar.origin.x + 4 + i * width, bar.origin.y + 4, width, 28);
    touch_t touch = ui_touch(modes[i].name, button);
    ui_tip(modes[i].tip);
    wb_colour_t ink =
        project.mode == (editor_mode_t)i ? COLOUR_TEXT : mixed(COLOUR_QUIET, COLOUR_TEXT, touch.hover);
    float words = text_width(FONT_BODY, modes[i].name), start = centre_of(button).x - (words + 24) / 2;
    skin_icon(modes[i].icon, wb_point(start + 9, centre_of(button).y + 1), 18, ink, touch.hover, touch.press);
    draw_text_in(FONT_BODY, modes[i].name, wb_rect(start + 24, button.origin.y + 1, words + 1, 28),
                 ALIGN_LEFT, ink);
    if (touch.over) ui_set_cursor(CURSOR_HAND);
    if (touch.clicked) project_set_mode(i);
  }
}
