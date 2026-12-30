// How the widgets work
//
// ui_touch is under everything. It works out what the mouse is doing to one rectangle. Every
// frame, whatever is drawn last under the mouse becomes the hot one for the next frame, so
// things in front win without anyone keeping track of depth. Pressing the hot one makes it
// active until the mouse is let go.
//
// The rest are drawings around ui_touch. Only a few things last longer than a frame: how
// far each widget's animations have played, how far each area is scrolled, the text being
// typed and the menu that is open.

#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/include/storage.h"
#include "input.h"
#include "rect.h"
#include "theme.h"

typedef unsigned int widget_id_t; // a number for a label. Zero is nothing

enum { MOST_WIDGETS = 1024, MOST_NUMBERS = 8, ITEM_SIZE = 64, TYPING_SIZE = 256, MOST_SCROLLS = 16 };
#define ITEM_HEIGHT (ui_is_compact() ? 38 : 24)
enum { DIVIDER_HEIGHT = 9 };

typedef struct {
  widget_id_t id;
  int last_frame;
  float hover, press, on;
  char label[ITEM_SIZE];
  wb_rect_t rect;
} widget_t;

typedef struct {
  widget_id_t id;
  float offset, highest, height;
} scroll_t;

static wb_rect_t window;
static wb_rect_t visible; // what is not clipped away
static float seconds;
static double clock_time;
static int frame;
static widget_t widgets[MOST_WIDGETS];
static int numbers[MOST_NUMBERS], number_count;
static cursor_t cursor;

static widget_id_t hot, next_hot, active;
static widget_id_t scroll_owner, next_scroll_owner;
static bool active_moved;

static scroll_t scrolls[MOST_SCROLLS];
static wb_rect_t scroll_window, clip_before, visible_before;
static widget_id_t scroll_id;

// What a finger has done since it landed.
enum { FINGER_SLIP = 8 }; // how far it can move and still count as staying in place
static struct {
  wb_point_t start;
  double since;
  bool has_moved, is_long_press;
  widget_id_t scrolls; // the area that it is scrolling
} finger;

// The field that is being typed in.
static struct {
  widget_id_t id;
  char text[TYPING_SIZE];
  int cursor, anchor; // the letters between them are selected
  bool ended, cancelled;
  char wanted[ITEM_SIZE]; // the label from ui_focus
} typing;

typedef struct {
  char text[ITEM_SIZE];
} item_t;
WB_DEFINE_ARRAY(items, item_t)

static struct {
  widget_id_t id;
  wb_rect_t from; // the button that opened it
  items_t items;
  int choice;
  double opened;
  bool was_refreshed; // by the button, which is still being drawn
} menu;

static struct {
  widget_id_t id;
  const char* text;
  char copy[200];
  double since;
} tip;

static widget_id_t last_id;
static bool last_over;

static widget_id_t id_for(const char* label);
static widget_t* widget_for(widget_id_t id, const char* label, wb_rect_t rect);
static void visible_part(const char* label, char shown[ITEM_SIZE]);
static float approach(float from, float to, float speed);
static void draw_button(wb_rect_t rect, icon_t icon, const char* label, wb_colour_t back, wb_colour_t ink,
                        touch_t touch, plate_t plate);
static void start_typing(widget_id_t id, const char* text);
static bool type_in(wb_rect_t rect, widget_id_t id, touch_t touch, const char* hint);
static void replace_selection(const char* with);
static int next_letter(const char* text, int from, int step);
static void run_menu(void);
static bool is_divider(const char* item);
static void run_tip(void);
static scroll_t* scroll_for(widget_id_t id);
static int open_menu_from(widget_id_t id, wb_rect_t rect, bool clicked, const char* const* items, int count);

static void follow_finger(void);

// ---- Every frame ----

void ui_start_frame(wb_rect_t area, float passed)
{
  window = visible = area;
  seconds = fminf(passed, 0.05f);
  clock_time += passed;
  frame++;
  number_count = 0;
  cursor = CURSOR_ARROW;
  hot = next_hot;
  next_hot = 0;
  scroll_owner = next_scroll_owner;
  next_scroll_owner = 0;
  last_id = 0;
  last_over = false;
  menu.was_refreshed = false;
  tip.text = NULL;
  follow_finger();
  // Pressing anywhere else finishes typing.
  if (input.pressed && typing.id != 0 && hot != typing.id) typing.ended = true;
}

static void follow_finger(void)
{
  if (input.pressed)
  {
    finger.start = input.mouse;
    finger.since = clock_time;
    finger.has_moved = finger.is_long_press = false;
    finger.scrolls = 0;
  }
  if (!input.is_touch || !input.down) return;
  float distance = hypotf(input.mouse.x - finger.start.x, input.mouse.y - finger.start.y);
  if (distance > FINGER_SLIP) finger.has_moved = true;
  if (!finger.has_moved && clock_time - finger.since > 0.4) finger.is_long_press = true;
}

bool ui_is_long_press(void)
{
  return finger.is_long_press && active != 0;
}

void ui_finish_frame(void)
{
  run_menu();
  run_tip();
  if (!input.down) active = 0;
  if (typing.ended && !input.pressed) typing.id = 0;
}

void ui_push(int number)
{
  if (number_count < MOST_NUMBERS) numbers[number_count++] = number;
}

void ui_pop(void)
{
  number_count--;
}

bool ui_is_busy(void)
{
  return typing.id != 0 || menu.id != 0;
}

bool ui_is_held(void)
{
  return active != 0;
}

void ui_let_go(void)
{
  active = 0;
}

bool ui_is_compact(void)
{
  return window.size.width < 760 || window.size.height < 500;
}

bool ui_is_landscape(void)
{
  return window.size.width > window.size.height;
}

const char* ui_typing(void)
{
  return typing.id != 0 ? typing.text : NULL;
}

void ui_set_typing(const char* text)
{
  snprintf(typing.text, sizeof(typing.text), "%s", text);
  typing.cursor = typing.anchor = strlen(typing.text);
}

void ui_finish_typing(void)
{
  if (typing.id != 0) typing.ended = true;
}

void ui_cover(wb_rect_t area)
{
  draw_rect(area, faded(colour(0x0B0F13), 0.72f));
  ui_touch("cover", area);
  ui_takes_scroll("cover", area);
}

void ui_set_cursor(cursor_t shape)
{
  cursor = shape;
}

cursor_t ui_get_cursor(void)
{
  return cursor;
}

// ---- Touch ----

touch_t ui_touch(const char* label, wb_rect_t rect)
{
  widget_id_t id = id_for(label);
  widget_t* widget = widget_for(id, label, rect);
  bool under_mouse = rect_contains(rect, input.mouse) && rect_contains(visible, input.mouse);
  if (under_mouse) next_hot = id;

  touch_t touch = {.over = hot == id && under_mouse && (active == 0 || active == id)};
  if (touch.over && input.pressed && active == 0)
  {
    active = id;
    active_moved = false;
    touch.pressed = true;
    touch.double_clicked = input.clicks == 2;
  }
  if (active == id)
  {
    touch.held = true;
    touch.released = input.released;
    touch.clicked = input.released && under_mouse;
  }
  widget->hover = approach(widget->hover, touch.over || touch.held, 14);
  widget->press = approach(widget->press, touch.held && under_mouse, 26);
  touch.hover = widget->hover;
  touch.press = widget->press;
  last_id = id;
  last_over = touch.over && !input.down;
  return touch;
}

bool ui_find(const char* label, wb_rect_t* rect)
{
  // The label can be the whole of what was given, or the part that is shown.
  for (int pass = 0; pass < 2; pass++)
  {
    for (int i = 0; i < MOST_WIDGETS; i++)
    {
      if (widgets[i].id == 0 || widgets[i].last_frame < frame - 1) continue;
      char shown[ITEM_SIZE];
      visible_part(widgets[i].label, shown);
      if (strcmp(pass == 0 ? widgets[i].label : shown, label) != 0) continue;
      *rect = widgets[i].rect;
      return true;
    }
  }
  return false;
}

// ---- Text and buttons ----

void ui_text(wb_rect_t rect, const char* text, wb_colour_t ink)
{
  draw_text_in(FONT_BODY, text, rect, ALIGN_LEFT, ink);
}

void ui_heading(wb_rect_t rect, const char* text)
{
  draw_text_in(FONT_SMALL, text, rect, ALIGN_LEFT, COLOUR_QUIET);
}

bool ui_button(wb_rect_t rect, icon_t icon, const char* label, button_style_t style)
{
  touch_t touch = ui_touch(label, rect);
  wb_colour_t back = COLOUR_RAISED;
  if (style == BUTTON_BRIGHT) back = COLOUR_ACCENT;
  if (style == BUTTON_DANGER) back = COLOUR_DANGER;
  back = mixed(back, colour(0xFFFFFF), touch.hover * 0.12f);
  if (style == BUTTON_BARE) back = faded(back, touch.hover);
  draw_button(rect, icon, label, back, COLOUR_TEXT, touch, style == BUTTON_BARE ? PLATE_FLAT : PLATE_RAISED);
  if (touch.over) cursor = CURSOR_HAND;
  return touch.clicked;
}

bool ui_icon_button(wb_rect_t rect, icon_t icon, const char* label, bool on)
{
  touch_t touch = ui_touch(label, rect);
  widget_t* widget = widget_for(last_id, label, rect);
  widget->on = approach(widget->on, on, 18);
  wb_colour_t back = mixed(faded(COLOUR_RAISED, touch.hover * 0.9f), COLOUR_ACCENT, widget->on);
  if (back.alpha > 0.01f) skin_plate(PLATE_FLAT, rect, back, 0, touch.press * 0.6f);
  wb_colour_t ink = mixed(mixed(COLOUR_QUIET, COLOUR_TEXT, touch.hover), COLOUR_TEXT, widget->on);
  float size = fminf(fminf(rect.size.width, rect.size.height), 26) - 4;
  skin_icon(icon, centre_of(rect), size, ink, touch.hover, touch.press);
  char shown[ITEM_SIZE];
  visible_part(label, shown);
  ui_tip(shown);
  if (touch.over) cursor = CURSOR_HAND;
  return touch.clicked;
}

void ui_button_off(wb_rect_t rect, icon_t icon, const char* label)
{
  ui_touch(label, rect);
  draw_button(rect, icon, label, faded(COLOUR_RAISED, 0.4f), COLOUR_FAINT, (touch_t){0}, PLATE_FLAT);
}

void ui_icon_button_off(wb_rect_t rect, icon_t icon, const char* label)
{
  ui_touch(label, rect);
  float size = fminf(fminf(rect.size.width, rect.size.height), 26) - 4;
  skin_icon(icon, centre_of(rect), size, faded(COLOUR_FAINT, 0.6f), 0, 0);
  char shown[ITEM_SIZE];
  visible_part(label, shown);
  ui_tip(shown);
}

static void draw_button(wb_rect_t rect, icon_t icon, const char* label, wb_colour_t back, wb_colour_t ink,
                        touch_t touch, plate_t plate)
{
  if (back.alpha > 0.01f) skin_plate(plate, rect, back, touch.hover * 0.6f, touch.press * 0.6f);
  char shown[ITEM_SIZE];
  visible_part(label, shown);
  float gap = 6, icon_size = icon != ICON_NONE ? 18 : 0;
  float words = text_width(FONT_BODY, shown), room = rect.size.width - 14;
  if (icon != ICON_NONE) room -= icon_size + gap;
  if (words > room) words = room;
  float total = words + (icon != ICON_NONE ? icon_size + gap : 0);
  float x = centre_of(rect).x - total / 2,
        y = centre_of(rect).y + (plate == PLATE_RAISED ? 1 : 0) - touch.press;
  if (icon != ICON_NONE)
  {
    skin_icon(icon, wb_point(x + icon_size / 2, y), icon_size, ink, touch.hover, touch.press);
    x += icon_size + gap;
  }
  draw_text_in(FONT_BODY, shown, wb_rect(x, y - 10, words + 1, 20), ALIGN_LEFT, ink);
}

bool ui_switch(wb_rect_t rect, const char* label, bool* on)
{
  touch_t touch = ui_touch(label, rect);
  widget_t* widget = widget_for(last_id, label, rect);
  if (touch.clicked) *on = !*on;
  widget->on = approach(widget->on, *on, 16);
  char shown[ITEM_SIZE];
  visible_part(label, shown);
  wb_rect_t area = rect;
  wb_rect_t track = cut_right(&area, SWITCH_WIDTH);
  skin_switch(wb_point(track.origin.x, centre_of(track).y - SWITCH_HEIGHT / 2.0f), COLOUR_EDGE, COLOUR_ACCENT,
              widget->on, touch.hover);
  ui_text(area, shown, mixed(COLOUR_QUIET, COLOUR_TEXT, touch.hover));
  if (touch.over) cursor = CURSOR_HAND;
  return touch.clicked;
}

// ---- Numbers ----

bool ui_number(wb_rect_t rect, const char* label, float* value, const number_style_t* style)
{
  static float value_before;
  touch_t touch = ui_touch(label, rect);
  widget_id_t id = last_id;
  char shown[ITEM_SIZE], number[ITEM_SIZE];
  visible_part(label, shown);
  bool changed = false;

  if (typing.id == id)
  {
    if (!type_in(rect, id, touch, "")) return false;
    char* end;
    float typed = strtof(typing.text, &end);
    if (typing.cancelled || end == typing.text || !isfinite(typed)) return false;
    typed = fminf(fmaxf(typed, style->lowest), style->highest);
    changed = typed != *value;
    *value = typed;
    return changed;
  }

  if (touch.pressed) value_before = *value;
  if (touch.held && fabsf(input.moved.x) > 0) active_moved = true;
  if (touch.held && active_moved)
  {
    float speed = input.shift ? 10 : input.alt ? 0.1f : 1;
    value_before += input.moved.x * style->step * speed;
    // Dragging lands on whole steps, but typing can go between them.
    float landed = roundf(value_before / (style->step * fminf(speed, 1))) * style->step * fminf(speed, 1);
    landed = fminf(fmaxf(landed, style->lowest), style->highest);
    changed = landed != *value;
    *value = landed;
  }
  snprintf(number, sizeof(number), "%.*f", style->decimals,
           fabsf(*value) < 0.5f * powf(10, -style->decimals) ? 0 : *value);
  if (touch.clicked && !active_moved) start_typing(id, number);

  skin_plate(PLATE_INSET, rect, mixed(COLOUR_FIELD, COLOUR_RAISED, touch.hover * 0.5f), 0, 0);
  wb_rect_t area = wb_rect(rect.origin.x + 8, rect.origin.y, rect.size.width - 16, rect.size.height);
  float label_width = text_width(FONT_SMALL, shown);
  if (shown[0] != '\0')
    draw_text_in(FONT_SMALL, shown, cut_left(&area, label_width + 4), ALIGN_LEFT, COLOUR_QUIET);
  if (style->unit != NULL)
  {
    float unit_width = text_width(FONT_SMALL, style->unit);
    if (area.size.width > unit_width + text_width(FONT_BODY, number))
      draw_text_in(FONT_SMALL, style->unit, cut_right(&area, unit_width + 2), ALIGN_RIGHT, COLOUR_FAINT);
  }
  draw_text_in(FONT_BODY, number, area, ALIGN_RIGHT, COLOUR_TEXT);
  if (touch.over || touch.held) cursor = CURSOR_SIDEWAYS;
  return changed;
}

// ---- Typing ----

bool ui_text_field(wb_rect_t rect, const char* label, char* text, int size, const char* hint)
{
  touch_t touch = ui_touch(label, rect);
  widget_id_t id = last_id;
  if (touch.over) cursor = CURSOR_TEXT;
  bool wanted = strcmp(typing.wanted, label) == 0;
  if (typing.id != id && (touch.pressed || wanted)) start_typing(id, text);
  if (wanted) typing.wanted[0] = '\0';

  if (typing.id == id)
  {
    if (!type_in(rect, id, touch, hint)) return false;
    if (typing.cancelled) return false;
    // Cut it to the room there is, without splitting a letter.
    int length = strlen(typing.text);
    while (length >= size)
      length = next_letter(typing.text, length, -1);
    typing.text[length] = '\0';
    bool changed = strcmp(text, typing.text) != 0;
    strcpy(text, typing.text);
    return changed;
  }
  skin_plate(PLATE_INSET, rect, mixed(COLOUR_FIELD, COLOUR_RAISED, touch.hover * 0.5f), 0, 0);
  wb_rect_t area = wb_rect(rect.origin.x + 8, rect.origin.y, rect.size.width - 16, rect.size.height);
  if (text[0] == '\0') ui_text(area, hint, COLOUR_FAINT);
  if (text[0] != '\0') ui_text(area, text, COLOUR_TEXT);
  return false;
}

void ui_focus(const char* label)
{
  snprintf(typing.wanted, sizeof(typing.wanted), "%s", label);
}

static void start_typing(widget_id_t id, const char* text)
{
  typing.id = id;
  typing.ended = typing.cancelled = false;
  snprintf(typing.text, sizeof(typing.text), "%s", text);
  typing.anchor = 0;
  typing.cursor = strlen(typing.text);
}

// Draws the field and changes the text. Returns whether typing has just finished.
static bool type_in(wb_rect_t rect, widget_id_t id, touch_t touch, const char* hint)
{
  if (input.text[0] != '\0' && !input.control) replace_selection(input.text);
  int length = strlen(typing.text);
  int steps[2] = {GLFW_KEY_LEFT, GLFW_KEY_RIGHT};
  for (int i = 0; i < 2; i++)
  {
    if (!input_take_key(steps[i])) continue;
    bool jump = typing.anchor != typing.cursor && !input.shift;
    int low = typing.cursor < typing.anchor ? typing.cursor : typing.anchor;
    int high = typing.cursor < typing.anchor ? typing.anchor : typing.cursor;
    typing.cursor = jump ? (i == 0 ? low : high) : next_letter(typing.text, typing.cursor, i == 0 ? -1 : 1);
    if (!input.shift) typing.anchor = typing.cursor;
  }
  if (input_take_key(GLFW_KEY_HOME))
  {
    typing.cursor = 0;
    if (!input.shift) typing.anchor = 0;
  }
  if (input_take_key(GLFW_KEY_END))
  {
    typing.cursor = length;
    if (!input.shift) typing.anchor = length;
  }
  if (input.control && input_take_key(GLFW_KEY_A))
  {
    typing.anchor = 0;
    typing.cursor = length;
  }
  if (input_take_key(GLFW_KEY_BACKSPACE))
  {
    if (typing.anchor == typing.cursor) typing.anchor = next_letter(typing.text, typing.cursor, -1);
    replace_selection("");
  }
  if (input_take_key(GLFW_KEY_DELETE))
  {
    if (typing.anchor == typing.cursor) typing.anchor = next_letter(typing.text, typing.cursor, 1);
    replace_selection("");
  }

  wb_rect_t area = wb_rect(rect.origin.x + 8, rect.origin.y, rect.size.width - 16, rect.size.height);
  if (touch.held)
  {
    // Find the letter nearest to the mouse.
    char before[TYPING_SIZE];
    int nearest = 0;
    float best = INFINITY;
    for (int i = 0; i <= (int)strlen(typing.text); i++)
    {
      snprintf(before, sizeof(before), "%.*s", i, typing.text);
      float distance = fabsf(area.origin.x + text_width(FONT_BODY, before) - input.mouse.x);
      if (distance < best) nearest = i;
      if (distance < best) best = distance;
    }
    // The press that opened the field selects everything, so only a later one moves the cursor.
    if (touch.pressed && !touch.double_clicked && active_moved == false && typing.id == id)
      typing.anchor = nearest;
    if (touch.pressed || fabsf(input.moved.x) > 0) typing.cursor = nearest;
    if (touch.double_clicked) typing.anchor = 0;
    if (touch.double_clicked) typing.cursor = strlen(typing.text);
  }

  skin_plate(PLATE_INSET, rect, COLOUR_FIELD, 0, 0);
  skin_plate(PLATE_RING, rect, COLOUR_ACCENT, 0, 0);
  char part[TYPING_SIZE];
  snprintf(part, sizeof(part), "%.*s", typing.cursor, typing.text);
  float cursor_x = area.origin.x + text_width(FONT_BODY, part);
  snprintf(part, sizeof(part), "%.*s", typing.anchor, typing.text);
  float anchor_x = area.origin.x + text_width(FONT_BODY, part);
  // Keep the cursor in view when the text is longer than its field.
  float shift = fmaxf(cursor_x - right_of(area), 0);
  wb_rect_t clip = draw_clip(inside(rect, 3));
  float low = fminf(cursor_x, anchor_x) - shift, y = centre_of(rect).y;
  if (cursor_x != anchor_x)
    draw_rect(wb_rect(low, y - 9, fabsf(cursor_x - anchor_x), 18), faded(COLOUR_ACCENT, 0.55f));
  if (typing.text[0] == '\0') ui_text(area, hint, COLOUR_FAINT);
  draw_text(FONT_BODY, typing.text, wb_point(area.origin.x - shift, y - 17 * 0.27f), COLOUR_TEXT);
  if (fmod(clock_time, 1) < 0.6) draw_rect(wb_rect(cursor_x - shift, y - 9, 1.5f, 18), COLOUR_CREAM);
  draw_restore_clip(clip);

  if (input_take_key(GLFW_KEY_ENTER) || input_take_key(GLFW_KEY_KP_ENTER) || input_take_key(GLFW_KEY_TAB))
    typing.ended = true;
  if (input_take_key(GLFW_KEY_ESCAPE)) typing.ended = typing.cancelled = true;
  input_take_all_keys();
  if (typing.ended) typing.id = 0;
  return typing.ended;
}

static void replace_selection(const char* with)
{
  int low = typing.cursor < typing.anchor ? typing.cursor : typing.anchor;
  int high = typing.cursor < typing.anchor ? typing.anchor : typing.cursor;
  char after[TYPING_SIZE];
  strcpy(after, typing.text + high);
  if (low + strlen(with) + strlen(after) + 1 > sizeof(typing.text)) return;
  strcpy(typing.text + low, with);
  strcat(typing.text, after);
  typing.cursor = typing.anchor = low + strlen(with);
}

// Skips the later bytes of a letter that has more than one.
static int next_letter(const char* text, int from, int step)
{
  int length = strlen(text), to = from + step;
  while (to > 0 && to < length && (text[to] & 0xC0) == 0x80)
    to += step;
  return to < 0 ? 0 : to > length ? length : to;
}

// ---- Menus ----

bool ui_choice_is_open(const char* label)
{
  return menu.id != 0 && menu.id == id_for(label);
}

int ui_choice(wb_rect_t rect, const char* label, const char* shown, const char* const* items, int count)
{
  touch_t touch = ui_touch(label, rect);
  widget_id_t id = last_id;
  skin_plate(PLATE_FLAT, rect, mixed(COLOUR_FIELD, COLOUR_RAISED, 0.55f + touch.hover * 0.35f), 0,
             touch.press * 0.4f);
  wb_rect_t area = wb_rect(rect.origin.x + 8, rect.origin.y, rect.size.width - 12, rect.size.height);
  wb_rect_t arrow = cut_right(&area, 16);
  skin_turned_icon(ICON_CHEVRON, centre_of(arrow), 14, COLOUR_QUIET, menu.id == id ? 90 : -90);
  ui_text(area, shown, COLOUR_TEXT);
  if (touch.over) cursor = CURSOR_HAND;
  return open_menu_from(id, rect, touch.clicked, items, count);
}

int ui_menu_button(wb_rect_t rect, icon_t icon, const char* label, const char* const* items, int count)
{
  bool clicked = ui_icon_button(rect, icon, label, false);
  return open_menu_from(last_id, rect, clicked, items, count);
}

static int open_menu_from(widget_id_t id, wb_rect_t rect, bool clicked, const char* const* items, int count)
{
  if (clicked && menu.id == 0)
  {
    menu.id = id;
    menu.choice = -1;
    menu.opened = clock_time;
  }
  if (menu.id != id) return -1;
  menu.was_refreshed = true;
  menu.from = rect;
  items_shrink_to(&menu.items, 0);
  for (int i = 0; i < count; i++)
  {
    item_t item;
    snprintf(item.text, ITEM_SIZE, "%s", items[i]);
    items_add(&menu.items, item);
  }
  if (menu.choice < 0) return -1;
  menu.id = 0;
  return menu.choice;
}

// A dash is a line between groups.
static bool is_divider(const char* item)
{
  return strcmp(item, "-") == 0;
}

static void run_menu(void)
{
  if (menu.id == 0) return;
  if (!menu.was_refreshed)
  {
    menu.id = 0;
    return;
  }
  float width = fmaxf(menu.from.size.width, 120);
  float items_height = 0;
  for (int i = 0; i < items_count(&menu.items); i++)
  {
    const char* item = items_at(&menu.items, i)->text;
    width = fmaxf(width, text_width(FONT_BODY, item) + 34);
    items_height += is_divider(item) ? DIVIDER_HEIGHT : ITEM_HEIGHT;
  }
  float full_height = items_height + 10;
  float below = menu.from.origin.y - window.origin.y - 8, above = top_of(window) - top_of(menu.from) - 8;
  bool goes_up = below < full_height && above > below;
  float height = fminf(full_height, goes_up ? above : below);
  float x = fminf(menu.from.origin.x, right_of(window) - width - 6);
  float y = goes_up ? top_of(menu.from) + 3 : menu.from.origin.y - height - 3;
  // It drops out of its button.
  float open = fminf((clock_time - menu.opened) * 9, 1);
  wb_rect_t rect = wb_rect(x, goes_up ? y : y + height * (1 - open), width, height * open);

  ui_touch("menu behind", window);
  ui_takes_scroll("menu behind", window);
  bool pressed_outside =
      input.pressed && !rect_contains(rect, input.mouse) && !rect_contains(menu.from, input.mouse);
  skin_plate(PLATE_SHADOW, wb_rect(rect.origin.x - 8, rect.origin.y - 11, width + 16, rect.size.height + 16),
             faded(colour(0), 0.6f), 0, 0);
  skin_plate(PLATE_FLAT, rect, colour(0x35414D), 0, 0);
  wb_rect_t area =
      ui_start_scroll(wb_rect(rect.origin.x, rect.origin.y + 5, width, fmaxf(rect.size.height - 10, 0)),
                      "menu", items_height);
  for (int i = 0; i < items_count(&menu.items); i++)
  {
    const char* item = items_at(&menu.items, i)->text;
    wb_rect_t row = cut_top(&area, is_divider(item) ? DIVIDER_HEIGHT : ITEM_HEIGHT);
    if (!ui_is_in_sight(row)) continue;
    char label[ITEM_SIZE + 16];
    snprintf(label, sizeof(label), "%s##%d", item, i);
    if (is_divider(item))
    {
      draw_rect(wb_rect(row.origin.x + 8, centre_of(row).y, row.size.width - 16, 1), COLOUR_FAINT);
      continue;
    }
    touch_t touch = ui_touch(label, row);
    if (touch.hover > 0.01f)
      skin_plate(PLATE_FLAT, wb_rect(row.origin.x + 4, row.origin.y, row.size.width - 8, row.size.height),
                 faded(COLOUR_ACCENT, touch.hover), 0, 0);
    draw_text_in(FONT_BODY, item,
                 wb_rect(row.origin.x + 14, row.origin.y, row.size.width - 20, row.size.height), ALIGN_LEFT,
                 COLOUR_TEXT);
    if (touch.over) cursor = CURSOR_HAND;
    if (touch.clicked) menu.choice = i;
  }
  ui_finish_scroll();
  if (pressed_outside || input_take_key(GLFW_KEY_ESCAPE)) menu.id = 0;
  input_take_all_keys();
}

// ---- Tooltips ----

void ui_tip(const char* text)
{
  if (!last_over) return;
  if (tip.id != last_id) tip.since = clock_time;
  tip.id = last_id;
  snprintf(tip.copy, sizeof(tip.copy), "%s", text);
  tip.text = tip.copy;
}

static void run_tip(void)
{
  if (tip.text == NULL) tip.id = 0;
  if (tip.text == NULL || menu.id != 0 || tip.copy[0] == '\0') return;
  float shown = (clock_time - tip.since - 0.45) * 8;
  if (shown <= 0) return;
  shown = fminf(shown, 1);
  float width = text_width(FONT_SMALL, tip.text) + 18;
  float x = fminf(fmaxf(input.mouse.x - width / 2, 6), right_of(window) - width - 6);
  float y = input.mouse.y - 44;
  if (y < 4) y = input.mouse.y + 20;
  wb_rect_t rect = wb_rect(x, y, width, 24);
  skin_plate(PLATE_FLAT, rect, faded(COLOUR_CREAM, shown), 0, 1 - shown);
  draw_text_in(FONT_SMALL, tip.text, rect, ALIGN_CENTRE, faded(colour(0x2A2118), shown));
}

// ---- Scrolling ----

wb_rect_t ui_start_scroll(wb_rect_t rect, const char* label, float content_height)
{
  scroll_id = id_for(label);
  scroll_t* scroll = scroll_for(scroll_id);
  scroll->highest = fmaxf(content_height - rect.size.height, 0);
  scroll->height = rect.size.height;
  if (ui_takes_scroll(label, rect) && input.scrolled.y != 0 && !input.control)
    scroll->offset -= input.scrolled.y * 36;
  // A finger drags the content itself. Once it has moved far enough up or down, whatever it
  // pressed is let go.
  if (input.is_touch && input.down && !input.pressed && rect_contains(rect, finger.start))
  {
    float x = fabsf(input.mouse.x - finger.start.x), y = fabsf(input.mouse.y - finger.start.y);
    // Something in front, such as a dialog, keeps the finger from what is behind it.
    bool can_start =
        finger.scrolls == 0 && !finger.is_long_press && scroll_owner == scroll_id && scroll->highest > 0;
    if (can_start && y > FINGER_SLIP && y > 1.5f * x) active = finger.scrolls = scroll_id;
    if (finger.scrolls == scroll_id) scroll->offset += input.moved.y;
  }
  scroll->offset = fminf(fmaxf(scroll->offset, 0), scroll->highest);
  scroll_window = rect;
  visible_before = visible;
  clip_before = draw_clip(rect);
  visible = rect;
  return wb_rect(rect.origin.x, top_of(rect) + scroll->offset - content_height, rect.size.width,
                 content_height);
}

void ui_finish_scroll(void)
{
  scroll_t* scroll = scroll_for(scroll_id);
  float content = scroll->highest + scroll->height;
  if (scroll->highest > 0.5f)
  {
    float size = fmaxf(scroll->height * scroll->height / content, 20);
    float room = scroll->height - size;
    float y = top_of(scroll_window) - size - room * scroll->offset / scroll->highest;
    wb_rect_t bar = wb_rect(right_of(scroll_window) - 8, y, 8, size);
    char label[24];
    snprintf(label, sizeof(label), "scroll bar %u", scroll_id);
    touch_t touch = ui_touch(label, bar);
    if (touch.held && room > 0) scroll->offset -= input.moved.y * scroll->highest / room;
    draw_rect(wb_rect(bar.origin.x + 3, bar.origin.y + 2, 3 + touch.hover, size - 4),
              faded(COLOUR_QUIET, 0.35f + touch.hover * 0.4f));
  }
  visible = visible_before;
  draw_restore_clip(clip_before);
}

void ui_scroll_to(const char* label, float top, float height)
{
  scroll_t* scroll = scroll_for(id_for(label));
  if (top < scroll->offset) scroll->offset = top;
  if (top + height > scroll->offset + scroll->height) scroll->offset = top + height - scroll->height;
}

bool ui_is_in_sight(wb_rect_t rect)
{
  return top_of(rect) > visible.origin.y && rect.origin.y < top_of(visible);
}

bool ui_takes_scroll(const char* label, wb_rect_t rect)
{
  widget_id_t id = id_for(label);
  if (rect_contains(rect, input.mouse) && rect_contains(visible, input.mouse)) next_scroll_owner = id;
  return scroll_owner == id;
}

static scroll_t* scroll_for(widget_id_t id)
{
  int i = 0;
  while (i < MOST_SCROLLS - 1 && scrolls[i].id != id && scrolls[i].id != 0)
    i++;
  scrolls[i].id = id;
  return &scrolls[i];
}

// ---- Helpers ----

static widget_id_t id_for(const char* label)
{
  widget_id_t id = 2166136261u;
  for (const char* letter = label; *letter != '\0'; letter++)
    id = (id ^ (unsigned char)*letter) * 16777619u;
  for (int i = 0; i < number_count; i++)
    id = (id ^ (unsigned int)(numbers[i] + 1)) * 16777619u;
  return id != 0 ? id : 1;
}

// Remembers a widget for as long as it is drawn. One that has just appeared starts over.
static widget_t* widget_for(widget_id_t id, const char* label, wb_rect_t rect)
{
  widget_t* oldest = &widgets[id % MOST_WIDGETS];
  for (int i = 0; i < 16; i++)
  {
    widget_t* widget = &widgets[(id + i) % MOST_WIDGETS];
    if (widget->id == id || widget->id == 0) oldest = widget;
    if (widget->id == id || widget->id == 0) break;
    if (widget->last_frame < oldest->last_frame) oldest = widget;
  }
  if (oldest->id != id || oldest->last_frame < frame - 1) *oldest = (widget_t){.id = id};
  oldest->last_frame = frame;
  oldest->rect = rect;
  snprintf(oldest->label, sizeof(oldest->label), "%s", label);
  return oldest;
}

static void visible_part(const char* label, char shown[ITEM_SIZE])
{
  const char* end = strstr(label, "##");
  int length = end != NULL ? (int)(end - label) : (int)strlen(label);
  snprintf(shown, ITEM_SIZE, "%.*s", length, label);
}

// Gets most of the way there quickly, and then eases in.
static float approach(float from, float to, float speed)
{
  float next = from + (to - from) * fminf(seconds * speed, 1);
  return fabsf(to - next) < 0.004f ? to : next;
}
