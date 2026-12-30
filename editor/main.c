// The WithBones editor. It cuts a picture into pieces, puts them together and animates them.
//
// draw_frame runs the whole editor once: it reads the input, and then each area of the
// window draws itself and acts on what was clicked. Those areas are in files of their own.
//
//   top_bar.c        files, undo and the three modes
//   canvas.c         the main surface. cut.c shows the picture on it, and pose.c the sprite
//   layers_panel.c   the tree of layers
//   inspector.c      everything about the selected layer
//   timeline.c       animations and their keyframes
//   dialogs.c        files, questions and help, in front of everything
//
// They all change the sprite in project.h, mostly through pieces.h and keys.h. ui.h has the
// buttons they are made of, and skin.h the sprites that those are made of.
//
// The same code runs in a window and, through Emscripten, on a web page.

#include <GLFW/glfw3.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#include "canvas.h"
#include "dialogs.h"
#include "input.h"
#include "keys.h"
#include "panels.h"
#include "pieces.h"
#include "rect.h"
#include "script.h"
#include "theme.h"

static const char help[] = {
#embed "help.txt"
    , 0};

static GLFWwindow* window;
static float scale; // pixels for each point

static bool open_window(bool is_hidden, bool is_small);
static bool asks_for_help(int count, char** arguments);
static bool read_arguments(int count, char** arguments, bool* is_hidden, bool* is_small);
static bool open_arguments(int count, char** arguments);
static void print_message(void);
static void draw_frame(void);
static void measure_window(wb_size_t* size);
static void run_areas(wb_rect_t area, float seconds);
static void run_compact_areas(wb_rect_t area, float seconds);
static void run_shortcuts(void);
static void run_file_shortcuts(void);
static void run_key_shortcuts(void);
static void delete_selected(void);
static void show_title(void);
static void show_cursor(void);

int main(int count, char** arguments)
{
  bool is_hidden = false, is_small = false;
  if (asks_for_help(count, arguments))
  {
    printf("%s", help);
    return 0;
  }
  if (!read_arguments(count, arguments, &is_hidden, &is_small)) return 2;
  if (!open_window(is_hidden, is_small)) return 1;
  wb_size_t size;
  measure_window(&size);
  if (!draw_load(scale) || !skin_load() || !project_start())
  {
    fprintf(stderr, "There is not enough memory to start\n");
    return 1;
  }
  input_listen(window);
  if (!open_arguments(count, arguments)) return 1;
#ifdef __EMSCRIPTEN__
  emscripten_set_main_loop(draw_frame, 0, true); // the browser asks for each frame
#else
  while (!dialogs_should_quit() && !script_has_quit())
    draw_frame();
  glfwTerminate();
#endif
  return 0;
}

// ---- Every frame ----

static void draw_frame(void)
{
  static double last;
  double now = glfwGetTime();
  float seconds = script_is_running() ? 1 / 60.0f : fmin(now - last, 0.25);
  last = now;
  glfwPollEvents();
  if (script_is_running()) script_run();
  if (glfwWindowShouldClose(window) && !dialogs_are_open()) dialogs_quit();
  glfwSetWindowShouldClose(window, false);

  wb_size_t size;
  measure_window(&size);
  const wb_rect_t area = wb_rect(0, 0, size.width, size.height);
  input_start_frame();
  draw_start_frame(size, scale);
  ui_start_frame(area, seconds);
  if (!dialogs_are_open()) run_shortcuts();
  run_areas(area, seconds);
  dialogs_run(area);
  ui_finish_frame();
  draw_flush();
  project_finish_frame(ui_is_held());

  show_title();
  show_cursor();
  script_finish_frame(window);
  glfwSwapBuffers(window);
}

static void run_areas(wb_rect_t area, float seconds)
{
  static float timeline_height = 300;
  static float shown; // how far the timeline has opened, from 0 to 1
  top_bar_run(cut_top(&area, TOP_BAR_HEIGHT));
  if (ui_is_compact())
  {
    run_compact_areas(area, seconds);
    return;
  }

  float target = project.mode == MODE_ANIMATE ? 1 : 0;
  shown += (target - shown) * 0.25f;
  if (fabsf(target - shown) < 0.01f) shown = target;
  timeline_height = fminf(timeline_height, area.size.height - 200);
  wb_rect_t bottom = cut_bottom(&area, roundf(timeline_height * shown));

  wb_rect_t left = cut_left(&area, LAYERS_WIDTH), right = cut_right(&area, INSPECTOR_WIDTH);
  canvas_run(area);
  layers_panel_run(left);
  inspector_run(right);
  if (shown == 0) return;
  wb_rect_t rest = bottom;
  bottom = wb_rect(bottom.origin.x, top_of(bottom) - timeline_height, bottom.size.width, timeline_height);
  timeline_run(bottom, seconds);
  // Its top edge can be dragged.
  touch_t edge = ui_touch("timeline edge", wb_rect(rest.origin.x, top_of(rest) - 4, rest.size.width, 8));
  if (edge.held) timeline_height = fminf(fmaxf(timeline_height + input.moved.y, 130), top_of(area) - 200);
  if (edge.over || edge.held) ui_set_cursor(CURSOR_UPRIGHT);
}

// On a phone the panels take turns in one sheet, below the surface or beside it.
static void run_compact_areas(wb_rect_t area, float seconds)
{
  enum { NONE, LAYERS, DETAILS, TIMELINE };
  static const char* const names[] = {"", "Layers", "Details", "Timeline"};
  static int shown = LAYERS;
  static editor_mode_t last_mode;
  if (project.mode != last_mode) shown = project.mode == MODE_ANIMATE ? TIMELINE : LAYERS;
  last_mode = project.mode;
  if (shown == TIMELINE && project.mode != MODE_ANIMATE) shown = LAYERS;

  const int count = project.mode == MODE_ANIMATE ? 3 : 2;
  bool is_beside = ui_is_landscape();
  wb_rect_t column = is_beside && shown != NONE ? cut_right(&area, fminf(340, area.size.width / 2)) : area;
  wb_rect_t tabs = cut_bottom(is_beside && shown != NONE ? &column : &area, 44);
  wb_rect_t sheet =
      is_beside ? column : cut_bottom(&area, shown == NONE ? 0 : roundf(area.size.height * 0.46f));
  canvas_run(area);
  if (shown == LAYERS) layers_panel_run(sheet);
  if (shown == DETAILS) inspector_run(sheet);
  if (shown == TIMELINE) timeline_run(sheet, seconds);

  ui_touch("tabs", tabs);
  draw_rect(tabs, COLOUR_EDGE);
  const float width = tabs.size.width / count;
  for (int i = 1; i <= count; i++)
    if (ui_button(inside(cut_left(&tabs, width), 3), ICON_NONE, names[i],
                  shown == i ? BUTTON_NORMAL : BUTTON_BARE))
      shown = shown == i ? NONE : i;
}

// ---- Fingers and the keyboard on a screen ----

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE void editor_set_touch(bool is_touch)
{
  input_set_touch(is_touch);
}

// Browsers only show a keyboard while they are telling the page about a touch. So the page calls
// this then, instead of waiting for the next frame. Returns the text being typed, or NULL.
EMSCRIPTEN_KEEPALIVE const char* editor_catch_up(void)
{
  for (int i = 0; i < 8 && input_is_waiting(); i++)
    draw_frame();
  draw_frame(); // a field that was just asked for is found in the frame after
  return ui_typing();
}

EMSCRIPTEN_KEEPALIVE void editor_typed(const char* text, bool is_done)
{
  ui_set_typing(text);
  if (is_done) ui_finish_typing();
}

EMSCRIPTEN_KEEPALIVE void editor_pinch(float x, float y, float across, float down, float zoom, bool is_start)
{
  int width, height;
  glfwGetWindowSize(window, &width, &height);
  if (is_start)
  {
    // The first finger was not a press after all.
    project_restart_change();
    cut_cancel();
    pose_cancel();
    ui_let_go();
  }
  if (!dialogs_are_open()) canvas_pinch(wb_point(x, height - y), wb_point(across, -down), zoom);
}
#endif

// ---- Shortcuts ----

static void run_shortcuts(void)
{
  if (ui_is_busy()) return;
  if (input_take_key(GLFW_KEY_ESCAPE))
  {
    // Give up a drag, or let go of what is selected.
    bool was_doing_something = ui_is_held() || cut_is_adding();
    project_restart_change();
    cut_cancel();
    pose_cancel();
    if (!was_doing_something && keys_selected_count() == 0) project_select(WB_NO_LAYER);
    keys_forget_selection();
  }
  // Nothing else should change the sprite in the middle of a drag.
  if (ui_is_held()) return;
  if (input.control)
  {
    run_file_shortcuts();
    return;
  }
  run_key_shortcuts();
}

static void run_file_shortcuts(void)
{
  if (input_take_key(GLFW_KEY_Z))
  {
    if (input.shift)
      project_redo();
    else
      project_undo();
  }
  if (input_take_key(GLFW_KEY_Y)) project_redo();
  if (input_take_key(GLFW_KEY_N)) dialogs_new();
  if (input_take_key(GLFW_KEY_O)) dialogs_open();
  if (input_take_key(GLFW_KEY_S) && wb_sprite_layer_count(project.sprite) > 0) dialogs_save(input.shift);
  if (input_take_key(GLFW_KEY_D)) pieces_duplicate();
  if (project.mode != MODE_ANIMATE) return;
  if (input_take_key(GLFW_KEY_A)) keys_select_all();
  if (input_take_key(GLFW_KEY_C)) keys_copy();
  if (input_take_key(GLFW_KEY_V)) keys_paste();
}

static void run_key_shortcuts(void)
{
  for (int mode = MODE_CUT; mode <= MODE_ANIMATE; mode++)
    if (input_take_key(GLFW_KEY_1 + mode)) project_set_mode(mode);
  if (input_take_key(GLFW_KEY_F1)) dialogs_help();
  if (input_take_key(GLFW_KEY_N))
  {
    project_set_mode(MODE_CUT);
    cut_start_new_piece();
  }
  if (input_take_key(GLFW_KEY_B)) pieces_add_bone();
  if (input_take_key(GLFW_KEY_DELETE) || input_take_key(GLFW_KEY_BACKSPACE)) delete_selected();
  if (project.layer != WB_NO_LAYER)
  {
    if (input_take_key(GLFW_KEY_LEFT_BRACKET)) pieces_send_backward(project.layer);
    if (input_take_key(GLFW_KEY_RIGHT_BRACKET)) pieces_bring_forward(project.layer);
  }

  float step = input.shift ? 10 : 1, x = 0, y = 0;
  if (input_take_key(GLFW_KEY_LEFT)) x = -step;
  if (input_take_key(GLFW_KEY_RIGHT)) x = step;
  if (input_take_key(GLFW_KEY_DOWN)) y = -step;
  if (input_take_key(GLFW_KEY_UP)) y = step;
  if ((x != 0 || y != 0) && project.mode == MODE_CUT) cut_nudge(x, y);
  if ((x != 0 || y != 0) && project.mode != MODE_CUT) pose_nudge(x, y);

  if (project.mode != MODE_ANIMATE || project.animation[0] == '\0') return;
  if (input_take_key(GLFW_KEY_SPACE)) project_play_or_pause();
  if (input_take_key(GLFW_KEY_COMMA)) project.time = keys_next_time(project.time, -1);
  if (input_take_key(GLFW_KEY_PERIOD)) project.time = keys_next_time(project.time, 1);
  if (input_take_key(GLFW_KEY_HOME)) project.time = 0;
  if (input_take_key(GLFW_KEY_END))
    project.time = wb_sprite_get_animation_length(project.sprite, project.animation);
  if (input_take_key(GLFW_KEY_G)) project.shows_ghosts = !project.shows_ghosts;
}

static void delete_selected(void)
{
  if (project.mode == MODE_CUT)
    pieces_remove();
  else if (keys_selected_count() > 0)
    keys_remove_selected();
  else
    project_say("Select keyframes to delete them. To delete a layer, use the list of layers");
}

// ---- The window ----

static bool open_window(bool is_hidden, bool is_small)
{
  if (!glfwInit()) return false;
  glfwWindowHint(GLFW_VISIBLE, !is_hidden);
  glfwWindowHint(GLFW_SCALE_TO_MONITOR, true);
  window = glfwCreateWindow(is_small ? 1040 : 1440, is_small ? 640 : 900, "WithBones", NULL, NULL);
  if (window == NULL) return false;
  glfwSetWindowSizeLimits(window, 1040, 640, GLFW_DONT_CARE, GLFW_DONT_CARE);
  glfwMakeContextCurrent(window);
  glfwSwapInterval(script_is_running() ? 0 : 1); // scripts run as fast as they can
  return true;
}

// Letters are baked for the screen's scale, so they have to be baked again if it changes.
static void measure_window(wb_size_t* size)
{
  int width, height, pixels_wide, pixels_high;
#ifdef __EMSCRIPTEN__
  // Fill the page.
  width = EM_ASM_INT({ return innerWidth; });
  height = EM_ASM_INT({ return innerHeight; });
  int width_now, height_now;
  glfwGetWindowSize(window, &width_now, &height_now);
  if (width != width_now || height != height_now) glfwSetWindowSize(window, width, height);
#endif
  glfwGetWindowSize(window, &width, &height);
  glfwGetFramebufferSize(window, &pixels_wide, &pixels_high);
  float before = scale;
  scale = width > 0 ? (float)pixels_wide / width : 1;
  if (before != 0 && fabsf(scale - before) > 0.01f) draw_load(scale);
  *size = wb_size(width, height);
}

static void show_title(void)
{
  static char shown[300];
  char title[300];
  const char* name = project.path[0] != '\0' ? file_name(project.path) : "New sprite";
  snprintf(title, sizeof(title), "%s%.255s – WithBones", project_has_unsaved_changes() ? "• " : "", name);
  if (strcmp(shown, title) == 0) return;
  strcpy(shown, title);
  glfwSetWindowTitle(window, title);
}

static void show_cursor(void)
{
#ifndef __EMSCRIPTEN__
  static const int shapes[] = {GLFW_ARROW_CURSOR,     GLFW_POINTING_HAND_CURSOR, GLFW_IBEAM_CURSOR,
                               GLFW_RESIZE_EW_CURSOR, GLFW_RESIZE_NS_CURSOR,     GLFW_CROSSHAIR_CURSOR};
  static GLFWcursor* cursors[CURSOR_CROSS + 1];
  static cursor_t shown = CURSOR_ARROW;
  cursor_t cursor = ui_get_cursor();
  if (cursor == shown) return;
  if (cursors[cursor] == NULL) cursors[cursor] = glfwCreateStandardCursor(shapes[cursor]);
  glfwSetCursor(window, cursors[cursor]);
  shown = cursor;
#endif
}

// ---- Arguments ----
//
// Name a sprite, a picture or both. --script FILE runs the commands in script.h, --hidden does
// not show the window, and --small makes it as small as it goes.

static bool asks_for_help(int count, char** arguments)
{
  for (int i = 1; i < count; i++)
    if (strcmp(arguments[i], "--help") == 0 || strcmp(arguments[i], "-h") == 0) return true;
  return false;
}

static bool read_arguments(int count, char** arguments, bool* is_hidden, bool* is_small)
{
  for (int i = 1; i < count; i++)
  {
    if (strcmp(arguments[i], "--hidden") == 0)
      *is_hidden = true;
    else if (strcmp(arguments[i], "--small") == 0)
      *is_small = true;
    else if (strcmp(arguments[i], "--script") == 0)
    {
      if (++i < count && script_load(arguments[i])) continue;
      fprintf(stderr, "Cannot read the script\n");
      return false;
    }
    else if (arguments[i][0] == '-')
    {
      fprintf(stderr, "There is no option %s. See wbedit --help\n", arguments[i]);
      return false;
    }
  }
  return true;
}

static void on_drop(GLFWwindow* self, int count, const char** paths)
{
  (void)self;
  // Sprites first, so that a picture dropped with one is for it.
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < count; i++)
      if (file_ends_with(paths[i], ".json") == (pass == 0)) file_add_arrival(paths[i]);
}

// Returns false if one cannot be opened, after printing why.
static bool open_arguments(int count, char** arguments)
{
  glfwSetDropCallback(window, on_drop);
  bool has_file = false;
  for (int i = 1; i < count; i++)
  {
    if (strcmp(arguments[i], "--script") == 0)
      i++;
    else if (strncmp(arguments[i], "--", 2) != 0)
      has_file = true;
  }
  // Sprites first, so that a picture named with one is for it.
  for (int pass = 0; pass < 2; pass++)
  {
    for (int i = 1; i < count; i++)
    {
      if (strcmp(arguments[i], "--script") == 0)
        i++;
      else if (strncmp(arguments[i], "--", 2) != 0 && file_ends_with(arguments[i], ".json") == (pass == 0))
      {
        bool worked = pass == 0 ? project_open(arguments[i]) : project_open_picture(arguments[i]);
        if (!worked && pass == 1) project_say("Cannot open %s", arguments[i]);
        if (!worked)
        {
          print_message();
          return false;
        }
      }
    }
  }
  if (!has_file) dialogs_welcome();
  print_message();
  return true;
}

// Whoever started the editor may only see the terminal.
static void print_message(void)
{
  float age;
  const char* message = project_message(&age);
  if (message != NULL) fprintf(stderr, "%s\n", message);
}
