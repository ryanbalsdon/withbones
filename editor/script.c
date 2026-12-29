// How scripts work
//
// script_run reads the next line whenever the last one's input has all been used. Its
// commands press the same buttons that a person would, by adding to the input.

#include "script.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "canvas.h"
#include "dialogs.h"
#include "input.h"
#include "keys.h"
#include "panels.h"
#include "pose.h"
#include "rect.h"
#include "ui.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wunused-function"
#endif
#include "../vendor/stb/stb_image_write.h"

static char *text, *next;
static int wait_frames;
static char shot[PATH_SIZE];
static bool has_quit;
static int random_left;

static void run_line(char* line);
static void click(wb_point_t at, int times);
static void drag(wb_point_t from, wb_point_t to);
static void turn(float degrees);
static void press_key(const char* keys, bool down, bool up);
static int key_named(const char* name);
static char* take_label(char* rest, char label[128]);
static wb_rect_t find(const char* label);
static void print_state(void);
static void print_outline(const char* layer);
static void do_anything(void);

bool script_load(const char* path)
{
  next = text = file_read(path);
  return text != NULL;
}

bool script_is_running(void)
{
  return text != NULL;
}

bool script_has_quit(void)
{
  return has_quit;
}

void script_run(void)
{
  if (text == NULL || input_is_waiting() || wait_frames-- > 0) return;
  if (random_left > 0)
  {
    do_anything();
    random_left--;
    return;
  }
  if (*next == '\0') return;
  char* line = next;
  next += strcspn(next, "\n");
  if (*next == '\n') *next++ = '\0';
  wait_frames = 2; // let the widgets notice
  if (line[0] != '\0' && line[0] != '#') run_line(line);
}

void script_finish_frame(GLFWwindow* window)
{
  if (shot[0] == '\0') return;
  int width, height;
  glfwGetFramebufferSize(window, &width, &height);
  unsigned char* pixels = malloc(width * height * 4);
  if (pixels != NULL)
  {
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    for (int i = 0; i < width * height; i++)
      pixels[i * 4 + 3] = 255;
    stbi_flip_vertically_on_write(true);
    if (!stbi_write_png(shot, width, height, 4, pixels, width * 4)) printf("cannot write %s\n", shot);
  }
  free(pixels);
  shot[0] = '\0';
}

// ---- Commands ----

static void run_line(char* line)
{
  char* rest = line + strcspn(line, " ");
  if (*rest == ' ') *rest++ = '\0';
  char label[128];
  float x = 0, y = 0, to_x = 0, to_y = 0;
  bool is_surface = strncmp(line, "surface-", 8) == 0;
  if (rest[0] == '"') rest = take_label(rest, label);
  sscanf(rest, "%f %f %f %f", &x, &y, &to_x, &to_y);
  wb_point_t from = wb_point(x, y), to = wb_point(to_x, to_y);
  if (is_surface)
  {
    from = canvas_to_screen(from);
    to = canvas_to_screen(to);
    line += 8;
  }

  if (strcmp(line, "open") == 0)
    dialogs_open_path(rest);
  else if (strcmp(line, "save") == 0)
    printf("save %s: %s\n", rest, project_save(rest) ? "ok" : "failed");
  else if (strcmp(line, "click") == 0 && !is_surface)
    click(centre_of(find(label)), 1);
  else if (strcmp(line, "double") == 0 && !is_surface)
    click(centre_of(find(label)), 2);
  else if (strcmp(line, "click") == 0 || strcmp(line, "click-at") == 0)
    click(from, 1);
  else if (strcmp(line, "double") == 0)
    click(from, 2);
  else if (strcmp(line, "hover") == 0)
    input_add_move(centre_of(find(label)));
  else if (strcmp(line, "move") == 0)
    input_add_move(from);
  else if (strcmp(line, "drag") == 0)
    drag(from, to);
  else if (strcmp(line, "drag-in") == 0)
  {
    wb_rect_t rect = find(label);
    drag(wb_point(rect.origin.x + x * rect.size.width, rect.origin.y + y * rect.size.height),
         wb_point(rect.origin.x + to_x * rect.size.width, rect.origin.y + to_y * rect.size.height));
  }
  else if (strcmp(line, "seek") == 0)
  {
    float height = centre_of(find("ruler")).y;
    drag(wb_point(timeline_x(project.time), height), wb_point(timeline_x(x), height));
  }
  else if (strcmp(line, "press-key") == 0 || strcmp(line, "drag-key") == 0)
  {
    // The selected layer's own row in the timeline.
    char row[WB_NAME_SIZE + 16];
    snprintf(row, sizeof(row), "%s##timeline row", project_layer_name(project.layer));
    float height = centre_of(find(row)).y;
    if (line[0] == 'p') click(wb_point(timeline_x(x), height), 1);
    if (line[0] == 'd') drag(wb_point(timeline_x(x), height), wb_point(timeline_x(y), height));
  }
  else if (strcmp(line, "turn") == 0)
    turn(x);
  else if (strcmp(line, "press") == 0)
    input_add_button(GLFW_MOUSE_BUTTON_LEFT, true);
  else if (strcmp(line, "release") == 0)
    input_add_button(GLFW_MOUSE_BUTTON_LEFT, false);
  else if (strcmp(line, "key") == 0)
    press_key(rest, true, true);
  else if (strcmp(line, "hold") == 0)
    press_key(rest, true, false);
  else if (strcmp(line, "let-go") == 0)
    press_key(rest, false, true);
  else if (strcmp(line, "scroll") == 0)
    input_add_scroll(x, y);
  else if (strcmp(line, "wait") == 0)
    wait_frames = x;
  else if (strcmp(line, "shot") == 0)
    snprintf(shot, sizeof(shot), "%s", rest);
  else if (strcmp(line, "state") == 0)
    print_state();
  else if (strcmp(line, "outline") == 0)
    print_outline(rest);
  else if (strcmp(line, "random") == 0)
  {
    random_left = x;
    srand(y);
  }
  else if (strcmp(line, "quit") == 0)
    has_quit = true;
  else if (strcmp(line, "type") == 0)
  {
    for (const char* letter = rest; *letter != '\0'; letter++)
      input_add_letter((unsigned char)*letter);
  }
  else
    printf("unknown command: %s\n", line);
}

static void click(wb_point_t at, int times)
{
  input_add_move(at);
  for (int i = 0; i < times; i++)
  {
    input_add_button(GLFW_MOUSE_BUTTON_LEFT, true);
    input_add_button(GLFW_MOUSE_BUTTON_LEFT, false);
  }
}

static void drag(wb_point_t from, wb_point_t to)
{
  enum { STEPS = 12 };
  input_add_move(from);
  input_add_button(GLFW_MOUSE_BUTTON_LEFT, true);
  for (int i = 1; i <= STEPS; i++)
    input_add_move(wb_point(from.x + (to.x - from.x) * i / STEPS, from.y + (to.y - from.y) * i / STEPS));
  input_add_button(GLFW_MOUSE_BUTTON_LEFT, false);
}

static void turn(float degrees)
{
  // Start from the bottom of the ring, which is clear of its knob.
  enum { STEPS = 24 };
  pose_mesh(project.time);
  wb_point_t pivot = canvas_to_screen(pose_pivot(project.layer));
  for (int i = 0; i <= STEPS; i++)
  {
    float angle = (-90 + degrees * i / STEPS) * (float)M_PI / 180;
    input_add_move(
        wb_point(pivot.x + cosf(angle) * POSE_RING_RADIUS, pivot.y + sinf(angle) * POSE_RING_RADIUS));
    if (i == 0) input_add_button(GLFW_MOUSE_BUTTON_LEFT, true);
  }
  input_add_button(GLFW_MOUSE_BUTTON_LEFT, false);
}

static void press_key(const char* keys, bool down, bool up)
{
  int modifiers = 0, key = 0;
  char copy[64];
  snprintf(copy, sizeof(copy), "%s", keys);
  for (char* name = strtok(copy, "+"); name != NULL; name = strtok(NULL, "+"))
  {
    key = key_named(name);
    if (key == GLFW_KEY_LEFT_CONTROL) modifiers |= GLFW_MOD_CONTROL;
    if (key == GLFW_KEY_LEFT_SHIFT) modifiers |= GLFW_MOD_SHIFT;
    if (key == GLFW_KEY_LEFT_ALT) modifiers |= GLFW_MOD_ALT;
  }
  if (down) input_add_key(key, modifiers, true);
  if (up) input_add_key(key, 0, false);
}

static int key_named(const char* name)
{
  static const struct {
    const char* name;
    int key;
  } names[] = {{"ctrl", GLFW_KEY_LEFT_CONTROL},
               {"shift", GLFW_KEY_LEFT_SHIFT},
               {"alt", GLFW_KEY_LEFT_ALT},
               {"space", GLFW_KEY_SPACE},
               {"enter", GLFW_KEY_ENTER},
               {"escape", GLFW_KEY_ESCAPE},
               {"delete", GLFW_KEY_DELETE},
               {"backspace", GLFW_KEY_BACKSPACE},
               {"left", GLFW_KEY_LEFT},
               {"right", GLFW_KEY_RIGHT},
               {"up", GLFW_KEY_UP},
               {"down", GLFW_KEY_DOWN},
               {"home", GLFW_KEY_HOME},
               {"end", GLFW_KEY_END},
               {"f1", GLFW_KEY_F1}};
  for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
    if (strcmp(names[i].name, name) == 0) return names[i].key;
  // GLFW numbers the other keys by their capital letters.
  return name[0] >= 'a' && name[0] <= 'z' ? name[0] - 'a' + 'A' : name[0];
}

// ---- Helpers ----

// Returns what follows it.
static char* take_label(char* rest, char label[128])
{
  size_t length = strcspn(rest + 1, "\"");
  snprintf(label, 128, "%.*s", (int)length, rest + 1);
  rest += 1 + length;
  return *rest == '"' ? rest + 1 : rest;
}

static wb_rect_t find(const char* label)
{
  wb_rect_t rect = {0};
  if (!ui_find(label, &rect)) printf("nothing is labelled \"%s\"\n", label);
  return rect;
}

static void print_state(void)
{
  float age;
  const char* message = project_message(&age);
  printf("mode %d, tool %s, layer \"%s\", animation \"%s\", time %.3f, layers %d, selected keys %d, undo "
         "\"%s\", "
         "unsaved %d, message \"%s\"\n",
         project.mode, movement_names[project.tool], project_layer_name(project.layer), project.animation,
         project.time, wb_sprite_layer_count(project.sprite), keys_selected_count(),
         project_undo_name() != NULL ? project_undo_name() : "", project_has_unsaved_changes(),
         message != NULL ? message : "");
  fflush(stdout);
}

static void print_outline(const char* layer)
{
  wb_point_t corners[4];
  int place = wb_sprite_find_layer(project.sprite, layer);
  if (place == WB_NO_LAYER) return;
  pose_mesh(project.time);
  wb_sprite_get_outline(project.sprite, place, corners);
  printf("outline of %s:", layer);
  for (int i = 0; i < 4; i++)
    printf(" %.4f,%.4f", corners[i].x, corners[i].y);
  printf("\n");
}

// One random click, drag, key or scroll, for finding mistakes that nobody thought of. It never
// saves or opens a file.
static void do_anything(void)
{
  static const char* const keys[] = {
      "1",      "2",      "3",      "w",      "e",           "r",     "t",        "n",
      "g",      "f",      "space",  "delete", "left",        "up",    "[",        "]",
      ",",      ".",      "home",   "end",    "escape",      "enter", "ctrl+z",   "ctrl+shift+z",
      "ctrl+a", "ctrl+c", "ctrl+v", "ctrl+d", "shift+right", "f1",    "backspace"};
  int width, height;
  glfwGetWindowSize(glfwGetCurrentContext(), &width, &height);
  wb_point_t from = wb_point(rand() % width, rand() % (height - TOP_BAR_HEIGHT));
  wb_point_t to = wb_point(rand() % width, rand() % (height - TOP_BAR_HEIGHT));
  int choice = rand() % 100;
  if (dialogs_are_open())
    press_key("escape", true, true);
  else if (choice < 40)
    click(from, 1 + rand() % 2);
  else if (choice < 65)
    drag(from, to);
  else if (choice < 70)
    input_add_scroll(rand() % 3 - 1, rand() % 5 - 2);
  else if (choice < 75)
    input_add_letter('a' + rand() % 26);
  else
    press_key(keys[rand() % (sizeof(keys) / sizeof(keys[0]))], true, true);
}
