// How the editor hears about the mouse and keyboard
//
// GLFW calls the listeners below at any time. They only add to the queue, and
// input_start_frame then works through it. See input.h for how much it takes at a time.

#include "input.h"
#include <math.h>
#include <string.h>

typedef enum { MOVE, BUTTON, KEY, LETTER, SCROLL } event_type_t;

typedef struct {
  event_type_t type;
  wb_point_t point; // of the mouse, or how far it scrolled
  int code;         // of the button, key or letter
  int modifiers;
  bool down;
} event_t;

enum { MOST_EVENTS = 1024, MOST_KEYS = 32 };

input_t input = {.reach = 1};

static event_t queue[MOST_EVENTS];
static int queue_start, queue_count;
static int keys[MOST_KEYS], key_count;
static double last_press;
static wb_point_t last_press_place;
static int window_height;
static bool real_mouse_is_off; // once a script moves it

static void add(event_t event);
static void take(event_t event);
static void press(void);
static void add_text(unsigned int letter);

// ---- Every frame ----

void input_start_frame(void)
{
  const wb_point_t before = input.mouse;
  input.pressed = input.released = false;
  input.scrolled = wb_point(0, 0);
  input.text[0] = '\0';
  key_count = 0;

  bool moved = false, done = false;
  while (queue_count > 0 && !done)
  {
    event_t event = queue[queue_start];
    // The mouse has to arrive before it presses, so that what is under it can notice.
    if (event.type == BUTTON && moved) break;
    queue_start = (queue_start + 1) % MOST_EVENTS;
    queue_count--;
    take(event);
    moved = moved || event.type == MOVE;
    // One key at a time too, so that its modifiers are still held when it is noticed.
    done = event.type == BUTTON || (event.type == KEY && event.down);
  }
  input.moved = wb_point(input.mouse.x - before.x, input.mouse.y - before.y);
}

bool input_take_key(int key)
{
  for (int i = 0; i < key_count; i++)
  {
    if (keys[i] != key) continue;
    keys[i] = 0;
    return true;
  }
  return false;
}

void input_take_all_keys(void)
{
  key_count = 0;
  input.text[0] = '\0';
}

bool input_is_waiting(void)
{
  return queue_count > 0;
}

// ---- Listen to the window ----

static void on_move(GLFWwindow* window, double x, double y)
{
  int width;
  glfwGetWindowSize(window, &width, &window_height);
  if (!real_mouse_is_off) add((event_t){.type = MOVE, .point = {x, window_height - y}});
}

static void on_button(GLFWwindow* window, int button, int action, int modifiers)
{
  (void)modifiers;
  if (real_mouse_is_off) return;
  if (input.is_touch)
  {
    // Emscripten reports that a finger has landed without saying where, so ask.
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    on_move(window, x, y);
  }
  add((event_t){.type = BUTTON, .code = button, .down = action == GLFW_PRESS});
  // A finger that has been lifted is not over anything.
  if (input.is_touch && action == GLFW_RELEASE) add((event_t){.type = MOVE, .point = {-10000, -10000}});
}

static void on_key(GLFWwindow* window, int key, int scancode, int action, int modifiers)
{
  (void)window;
  (void)scancode;
  add((event_t){.type = KEY, .code = key, .modifiers = modifiers, .down = action != GLFW_RELEASE});
}

static void on_letter(GLFWwindow* window, unsigned int letter)
{
  (void)window;
  add((event_t){.type = LETTER, .code = letter});
}

static void on_scroll(GLFWwindow* window, double x, double y)
{
  (void)window;
  add((event_t){.type = SCROLL, .point = {x, y}});
}

void input_listen(GLFWwindow* window)
{
  glfwSetCursorPosCallback(window, on_move);
  glfwSetMouseButtonCallback(window, on_button);
  glfwSetKeyCallback(window, on_key);
  glfwSetCharCallback(window, on_letter);
  glfwSetScrollCallback(window, on_scroll);
}

// ---- Pretend ----

void input_set_touch(bool is_touch)
{
  input.is_touch = is_touch;
  input.reach = is_touch ? 2 : 1;
}

void input_add_move(wb_point_t mouse)
{
  real_mouse_is_off = true;
  add((event_t){.type = MOVE, .point = mouse});
}

void input_add_button(int button, bool down)
{
  add((event_t){.type = BUTTON, .code = button, .down = down});
}

void input_add_key(int key, int modifiers, bool down)
{
  add((event_t){.type = KEY, .code = key, .modifiers = modifiers, .down = down});
}

void input_add_letter(unsigned int letter)
{
  add((event_t){.type = LETTER, .code = letter});
}

void input_add_scroll(float x, float y)
{
  add((event_t){.type = SCROLL, .point = {x, y}});
}

// ---- Helpers ----

static void add(event_t event)
{
  if (queue_count == MOST_EVENTS) return;
  queue[(queue_start + queue_count) % MOST_EVENTS] = event;
  queue_count++;
}

static void take(event_t event)
{
  switch (event.type)
  {
  case MOVE:
    input.mouse = event.point;
    break;
  case BUTTON:
    if (event.code != GLFW_MOUSE_BUTTON_LEFT) input.panning = event.down;
    if (event.code != GLFW_MOUSE_BUTTON_LEFT) break;
    input.down = event.down;
    input.pressed = event.down;
    input.released = !event.down;
    if (event.down) press();
    break;
  case KEY:
    input.shift = (event.modifiers & GLFW_MOD_SHIFT) != 0;
    input.control = (event.modifiers & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER)) != 0;
    input.alt = (event.modifiers & GLFW_MOD_ALT) != 0;
    // Some systems report a modifier's own key without counting it as held yet.
    if (event.code == GLFW_KEY_LEFT_SHIFT || event.code == GLFW_KEY_RIGHT_SHIFT) input.shift = event.down;
    if (event.code == GLFW_KEY_LEFT_ALT || event.code == GLFW_KEY_RIGHT_ALT) input.alt = event.down;
    if (event.code == GLFW_KEY_LEFT_CONTROL || event.code == GLFW_KEY_RIGHT_CONTROL ||
        event.code == GLFW_KEY_LEFT_SUPER || event.code == GLFW_KEY_RIGHT_SUPER)
      input.control = event.down;
    if (event.code == GLFW_KEY_SPACE) input.space = event.down;
    if (event.down && key_count < MOST_KEYS) keys[key_count++] = event.code;
    break;
  case LETTER:
    add_text(event.code);
    break;
  case SCROLL:
    input.scrolled.x += event.point.x;
    input.scrolled.y += event.point.y;
    break;
  }
}

static void press(void)
{
  double now = glfwGetTime();
  float distance = hypotf(input.mouse.x - last_press_place.x, input.mouse.y - last_press_place.y);
  bool again = now - last_press < 0.4 && distance < 4;
  input.clicks = again ? input.clicks + 1 : 1;
  last_press = now;
  last_press_place = input.mouse;
}

static void add_text(unsigned int letter)
{
  size_t length = strlen(input.text);
  if (length + 5 > sizeof(input.text)) return;
  char* end = input.text + length;
  if (letter < 0x80)
  {
    *end++ = letter;
  }
  else if (letter < 0x800)
  {
    *end++ = 0xC0 | letter >> 6;
    *end++ = 0x80 | (letter & 0x3F);
  }
  else if (letter < 0x10000)
  {
    *end++ = 0xE0 | letter >> 12;
    *end++ = 0x80 | (letter >> 6 & 0x3F);
    *end++ = 0x80 | (letter & 0x3F);
  }
  *end = '\0';
}
