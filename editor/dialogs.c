// How dialogs work
//
// Only one is open at a time, and dialogs_run draws it. Anything that would lose changes
// waits in the pending path while the question about them is open.

#include "dialogs.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "canvas.h"
#include "input.h"
#include "project.h"
#include "rect.h"
#include "theme.h"
#include "ui.h"

typedef enum {
  DIALOG_NONE,
  DIALOG_WELCOME,
  DIALOG_OPEN,
  DIALOG_SAVE,
  DIALOG_UNSAVED, // save before losing changes?
  DIALOG_REPLACE, // write over a file?
  DIALOG_PICTURE, // for this sprite, or a new one?
  DIALOG_HELP
} dialog_t;

typedef enum { NOTHING, NEW, OPEN, OPEN_IN_NEW, QUIT } pending_t;

#ifdef __EMSCRIPTEN__
static const bool is_web = true;
#else
static const bool is_web = false;
#endif

static dialog_t dialog;
static pending_t pending; // what to do once unsaved changes are dealt with
static char pending_path[PATH_SIZE];
static bool should_quit;

static char folder[PATH_SIZE], chosen[256];
static file_entry_t* entries;
static int entry_count;

static void run_welcome(wb_rect_t window);
static void run_files(wb_rect_t window);
static void run_unsaved(wb_rect_t window);
static void run_replace(wb_rect_t window);
static void run_picture(wb_rect_t window);
static void run_help(wb_rect_t window);
static void do_or_ask(pending_t what);
static void do_pending(void);
static void open_now(const char* path);
static void save_to(const char* path);
static void run_folder(wb_rect_t area);
static bool run_file_list(wb_rect_t area);
static void show_folder(const char* path);
static void go_up(void);
static wb_rect_t panel(wb_rect_t window, float width, float height, const char* title);
static bool is_picture(const char* path);

void dialogs_run(wb_rect_t window)
{
  char arrived[PATH_SIZE];
  bool can_take = dialog == DIALOG_NONE || dialog == DIALOG_WELCOME || dialog == DIALOG_OPEN;
  if (can_take && file_take_arrival(arrived)) dialogs_open_path(arrived);
  if (dialog == DIALOG_NONE) return;
  ui_cover(window);
  switch (dialog)
  {
  case DIALOG_WELCOME:
    run_welcome(window);
    break;
  case DIALOG_OPEN:
  case DIALOG_SAVE:
    run_files(window);
    break;
  case DIALOG_UNSAVED:
    run_unsaved(window);
    break;
  case DIALOG_REPLACE:
    run_replace(window);
    break;
  case DIALOG_PICTURE:
    run_picture(window);
    break;
  case DIALOG_HELP:
    run_help(window);
    break;
  case DIALOG_NONE:
    break;
  }
  if (!ui_is_busy() && input_take_key(GLFW_KEY_ESCAPE)) dialog = DIALOG_NONE;
}

bool dialogs_are_open(void)
{
  return dialog != DIALOG_NONE;
}

bool dialogs_should_quit(void)
{
  return should_quit;
}

// ---- Open them ----

void dialogs_new(void)
{
  do_or_ask(NEW);
}

void dialogs_open(void)
{
  if (is_web)
  {
    file_ask();
    return;
  }
  dialog = DIALOG_OPEN;
  chosen[0] = '\0';
  if (project.path[0] != '\0')
    file_folder(project.path, folder);
  else if (project.picture_path[0] != '\0')
    file_folder(project.picture_path, folder);
  show_folder(folder[0] != '\0' ? folder : ".");
}

void dialogs_open_path(const char* path)
{
  if (dialog != DIALOG_NONE) dialog = DIALOG_NONE;
  snprintf(pending_path, PATH_SIZE, "%s", path);
  if (!is_picture(path))
  {
    do_or_ask(OPEN);
    return;
  }
  // A sprite without its picture, or nothing at all, can only want it here. Opening the same
  // one again brings in changes that were made to it.
  bool is_same = strcmp(path, project.picture_path) == 0;
  if (wb_sprite_layer_count(project.sprite) == 0 || !project_has_picture() || is_same)
    open_now(path);
  else
    dialog = DIALOG_PICTURE;
}

void dialogs_save(bool asks_for_name)
{
  if (project.path[0] != '\0' && !asks_for_name)
  {
    save_to(project.path);
    return;
  }
  dialog = DIALOG_SAVE;
  const char* like = project.path[0] != '\0' ? project.path : project.picture_path;
  if (like[0] != '\0') file_folder(like, folder);
  const char* name = like[0] != '\0' ? file_name(like) : "sprite";
  const char* dot = strrchr(name, '.');
  snprintf(chosen, sizeof(chosen), "%.*s.json", dot != NULL ? (int)(dot - name) : (int)strlen(name), name);
  show_folder(folder[0] != '\0' ? folder : ".");
  ui_focus("file name");
}

void dialogs_help(void)
{
  dialog = DIALOG_HELP;
}

void dialogs_welcome(void)
{
  dialog = DIALOG_WELCOME;
}

void dialogs_quit(void)
{
  do_or_ask(QUIT);
}

// ---- Do what was asked ----

static void do_or_ask(pending_t what)
{
  pending = what;
  if (project_has_unsaved_changes())
    dialog = DIALOG_UNSAVED;
  else
    do_pending();
}

static void do_pending(void)
{
  dialog = DIALOG_NONE;
  pending_t what = pending;
  pending = NOTHING;
  if (what == NEW || what == OPEN_IN_NEW) project_new();
  if (what == NEW) canvas_reset_views();
  if (what == OPEN || what == OPEN_IN_NEW) open_now(pending_path);
  if (what == QUIT) should_quit = true;
}

static void open_now(const char* path)
{
  bool worked = is_picture(path) ? project_open_picture(path) : project_open(path);
  if (!worked)
  {
    if (is_picture(path)) project_say("%s is not a picture that can be read", file_name(path));
    return;
  }
  cut_cancel();
  pose_cancel();
  canvas_reset_views();
}

static void save_to(const char* path)
{
  dialog = DIALOG_NONE;
  if (!project_save(path))
  {
    pending = NOTHING;
    project_say("Could not save %s", path);
    return;
  }
  project_say(is_web ? "Downloaded %s" : "Saved %s", file_name(path));
  if (pending != NOTHING) do_pending();
}

// ---- Welcome ----

static void run_welcome(wb_rect_t window)
{
  wb_rect_t area = panel(window, 460, 330, NULL);
  draw_text_in(FONT_BRAND, "WithBones", cut_top(&area, 50), ALIGN_CENTRE, COLOUR_CREAM);
  draw_text_in(FONT_BODY, "Cut a picture into pieces and bring it to life", cut_top(&area, 26), ALIGN_CENTRE,
               COLOUR_QUIET);
  cut_top(&area, 22);
  wb_rect_t middle = rect_around(centre_of(area), 300, area.size.height);
  wb_rect_t button = cut_top(&middle, 42);
  if (ui_button(button, ICON_FOLDER, "Open a picture or sprite", BUTTON_BRIGHT)) dialogs_open();
  cut_top(&middle, 10);
  if (ui_button(cut_top(&middle, 42), ICON_PLAY, "Try the dinosaur", BUTTON_NORMAL))
  {
    dialog = DIALOG_NONE;
    project_open_example();
    canvas_reset_views();
  }
  cut_top(&middle, 10);
  if (ui_button(cut_top(&middle, 32), ICON_NONE, "Start with nothing", BUTTON_BARE)) dialog = DIALOG_NONE;
  draw_text_in(FONT_SMALL, "You can also drop files on this window", cut_bottom(&area, 20), ALIGN_CENTRE,
               COLOUR_FAINT);
}

// ---- Files ----

static void run_files(wb_rect_t window)
{
  // A web page has no folders to show, only a name to download with.
  bool saves = dialog == DIALOG_SAVE;
  wb_rect_t area = panel(window, 620, is_web ? 180 : 480, saves ? "Save sprite" : "Open a picture or sprite");
  if (!is_web) run_folder(cut_top(&area, 38));

  wb_rect_t buttons = cut_bottom(&area, 34);
  if (saves)
  {
    cut_bottom(&area, 10);
    wb_rect_t name = cut_bottom(&area, 30);
    ui_text(cut_left(&name, 56), "Name", COLOUR_QUIET);
    ui_text_field(name, "file name", chosen, sizeof(chosen), "sprite.json");
  }
  cut_bottom(&area, 10);
  bool accepts = !is_web && run_file_list(area);

  if (!ui_is_busy() && input_take_key(GLFW_KEY_ENTER)) accepts = true;
  if (chosen[0] == '\0')
    ui_button_off(cut_right(&buttons, 110), ICON_NONE, saves ? "Save" : "Open");
  else if (ui_button(cut_right(&buttons, 110), ICON_NONE, saves ? "Save" : "Open", BUTTON_BRIGHT))
    accepts = true;
  cut_right(&buttons, 8);
  if (ui_button(cut_right(&buttons, 110), ICON_NONE, "Cancel", BUTTON_NORMAL))
  {
    dialog = DIALOG_NONE;
    pending = NOTHING;
  }
  if (!accepts || chosen[0] == '\0' || dialog == DIALOG_NONE) return;

  char path[PATH_SIZE];
  if (saves && !file_ends_with(chosen, ".json"))
    strncat(chosen, ".json", sizeof(chosen) - strlen(chosen) - 1);
  file_join(folder, chosen, path);
  if (!saves)
    dialogs_open_path(path);
  else if (file_exists(path) && strcmp(path, project.path) != 0)
    dialog = DIALOG_REPLACE;
  else
    save_to(path);
}

static void run_folder(wb_rect_t area)
{
  cut_bottom(&area, 8);
  if (ui_button(cut_left(&area, 60), ICON_NONE, "Up", BUTTON_NORMAL)) go_up();
  cut_left(&area, 10);
  // The end of a long path matters more than its start.
  const char* shown = folder;
  while (text_width(FONT_SMALL, shown) > area.size.width && strchr(shown + 1, '/') != NULL)
    shown = strchr(shown + 1, '/');
  draw_text_in(FONT_SMALL, shown, area, ALIGN_LEFT, COLOUR_QUIET);
}

// Returns whether a file was double-clicked.
static bool run_file_list(wb_rect_t area)
{
  bool is_accepted = false;
  skin_plate(PLATE_INSET, area, COLOUR_FIELD, 0, 0);
  wb_rect_t list = inside(area, 5);
  wb_rect_t rows = ui_start_scroll(list, "files", entry_count * 25);
  char next_folder[PATH_SIZE] = "";
  for (int i = 0; i < entry_count; i++)
  {
    wb_rect_t row = cut_top(&rows, 25);
    char label[300];
    snprintf(label, sizeof(label), "%.255s##file", entries[i].name);
    touch_t touch = ui_touch(label, row);
    bool is_chosen = strcmp(entries[i].name, chosen) == 0 && !entries[i].is_folder;
    if (is_chosen)
      skin_plate(PLATE_FLAT, row, COLOUR_ACCENT, 0, 0);
    else if (touch.hover > 0.01f)
      skin_plate(PLATE_FLAT, row, faded(COLOUR_RAISED, touch.hover * 0.7f), 0, 0);
    icon_t icon = entries[i].is_folder          ? ICON_FOLDER
                  : is_picture(entries[i].name) ? ICON_PICTURE
                                                : ICON_FIGURE;
    skin_icon(icon, wb_point(row.origin.x + 16, centre_of(row).y), 17,
              entries[i].is_folder ? COLOUR_SELECTED : COLOUR_CREAM, 0, 0);
    ui_text(wb_rect(row.origin.x + 32, row.origin.y, row.size.width - 44, row.size.height), entries[i].name,
            COLOUR_TEXT);
    if (touch.over) ui_set_cursor(CURSOR_HAND);
    if (touch.clicked && entries[i].is_folder) file_join(folder, entries[i].name, next_folder);
    if (touch.clicked && !entries[i].is_folder) snprintf(chosen, sizeof(chosen), "%s", entries[i].name);
    if (touch.double_clicked && !entries[i].is_folder) is_accepted = true;
  }
  ui_finish_scroll();
  if (entry_count == 0) draw_text_in(FONT_BODY, "Nothing to open here", area, ALIGN_CENTRE, COLOUR_FAINT);
  if (next_folder[0] != '\0') show_folder(next_folder);
  return is_accepted;
}

static void show_folder(const char* path)
{
  char full[PATH_SIZE];
  file_full_path(path, full);
  snprintf(folder, sizeof(folder), "%s", full);
  free(entries);
  entry_count = file_list(folder, dialog == DIALOG_SAVE ? ".json" : ".json.png.jpg.jpeg", &entries);
  if (dialog == DIALOG_OPEN) chosen[0] = '\0';
}

static void go_up(void)
{
  char above[PATH_SIZE];
  file_folder(folder, above);
  show_folder(above);
}

// ---- Questions ----

static void run_unsaved(wb_rect_t window)
{
  wb_rect_t area = panel(window, 440, 170, "Save your changes first?");
  const char* name = project.path[0] != '\0' ? file_name(project.path) : "This sprite";
  char text[320];
  snprintf(text, sizeof(text), "%s has changes that are not saved.", name);
  ui_text(cut_top(&area, 24), text, COLOUR_QUIET);
  wb_rect_t buttons = cut_bottom(&area, 34);
  if (ui_button(cut_right(&buttons, 110), ICON_DISK, "Save", BUTTON_BRIGHT)) dialogs_save(false);
  cut_right(&buttons, 8);
  if (ui_button(cut_right(&buttons, 110), ICON_NONE, "Do not save", BUTTON_NORMAL)) do_pending();
  cut_right(&buttons, 8);
  if (ui_button(cut_right(&buttons, 110), ICON_NONE, "Cancel", BUTTON_NORMAL)) dialog = DIALOG_NONE;
}

static void run_replace(wb_rect_t window)
{
  wb_rect_t area = panel(window, 440, 170, "Replace this file?");
  char text[320];
  snprintf(text, sizeof(text), "There is already a file called %.250s.", chosen);
  ui_text(cut_top(&area, 24), text, COLOUR_QUIET);
  wb_rect_t buttons = cut_bottom(&area, 34);
  char path[PATH_SIZE];
  file_join(folder, chosen, path);
  if (ui_button(cut_right(&buttons, 110), ICON_NONE, "Replace", BUTTON_DANGER)) save_to(path);
  cut_right(&buttons, 8);
  if (ui_button(cut_right(&buttons, 110), ICON_NONE, "Go back", BUTTON_NORMAL)) dialog = DIALOG_SAVE;
}

static void run_picture(wb_rect_t window)
{
  wb_rect_t area = panel(window, 460, 170, "What is this picture for?");
  ui_text(cut_top(&area, 24), "The sprite can wear it instead, with the same pieces.", COLOUR_QUIET);
  wb_rect_t buttons = cut_bottom(&area, 34);
  if (ui_button(cut_right(&buttons, 120), ICON_NONE, "This sprite", BUTTON_BRIGHT))
  {
    dialog = DIALOG_NONE;
    open_now(pending_path);
    return;
  }
  cut_right(&buttons, 8);
  if (ui_button(cut_right(&buttons, 120), ICON_NONE, "A new sprite", BUTTON_NORMAL))
  {
    do_or_ask(OPEN_IN_NEW);
    return;
  }
  cut_right(&buttons, 8);
  if (ui_button(cut_right(&buttons, 100), ICON_NONE, "Cancel", BUTTON_NORMAL)) dialog = DIALOG_NONE;
}

// ---- Help ----

static void run_help(wb_rect_t window)
{
  static const char* const lines[][2] = {
      {"1  2  3", "Cut, Layout, Animate"},
      {"W  E  R  T", "Move, rotate, scale, pivot"},
      {"N", "New piece"},
      {"B", "New bone, to move layers together"},
      {"[  ]", "Behind or in front of the next layer"},
      {"Arrows", "Nudge. Shift goes further"},
      {"Space", "Play or pause"},
      {",  .", "Keyframe before or after"},
      {"G", "Show the poses before and after"},
      {"Delete", "Delete keyframes, or a piece while cutting"},
      {"Ctrl+C  Ctrl+V", "Copy and paste keyframes"},
      {"Ctrl+D", "Duplicate a layer"},
      {"Ctrl+Z  Ctrl+Shift+Z", "Undo and redo"},
      {"Hold Shift", "Drag straight, or turn by 15°"},
      {"Hold Alt", "Drag without snapping. Click for the layer behind"},
      {"Scroll", "Zoom. In the timeline, with Ctrl"},
      {"Right drag", "Pan. So does dragging empty space"},
  };
  const int count = sizeof(lines) / sizeof(lines[0]);
  wb_rect_t area = panel(window, 560, count * 23 + 126, "Shortcuts");
  for (int i = 0; i < count; i++)
  {
    wb_rect_t row = cut_top(&area, 23);
    ui_text(cut_left(&row, 170), lines[i][0], COLOUR_CREAM);
    ui_text(row, lines[i][1], COLOUR_QUIET);
  }
  wb_rect_t buttons = cut_bottom(&area, 34);
  if (ui_button(cut_right(&buttons, 110), ICON_NONE, "Close", BUTTON_BRIGHT)) dialog = DIALOG_NONE;
}

// ---- Helpers ----

// Returns the area inside it.
static wb_rect_t panel(wb_rect_t window, float width, float height, const char* title)
{
  wb_rect_t rect = rect_around(centre_of(window), fminf(width, window.size.width - 20),
                               fminf(height, window.size.height - 20));
  ui_touch("dialog", rect);
  skin_plate(PLATE_SHADOW, inside(rect, -10), faded(colour(0), 0.6f), 0, 0);
  skin_plate(PLATE_FLAT, rect, colour(0x2C3742), 0, 0);
  wb_rect_t area = inside(rect, 20);
  if (title == NULL) return area;
  ui_text(cut_top(&area, 26), title, COLOUR_CREAM);
  cut_top(&area, 8);
  return area;
}

static bool is_picture(const char* path)
{
  return file_ends_with(path, ".png") || file_ends_with(path, ".jpg") || file_ends_with(path, ".jpeg");
}
