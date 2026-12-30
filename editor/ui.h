#ifndef EDITOR_UI_H
#define EDITOR_UI_H

// Buttons, fields and menus.
//
// There are no widget objects to look after. Calling ui_button draws a button and returns
// whether it was just clicked. A widget is known by its label, so two that are shown
// together need different ones. Whatever follows ## in a label is not drawn, and calls
// between ui_push and ui_pop have the number added to their labels.

#include "draw.h"
#include "skin.h"

// What the mouse is doing to a part of the window. Everything that can be clicked or dragged
// starts with ui_touch.
typedef struct {
  bool over;           // the mouse is on it, and nothing is in front of it
  bool pressed;        // just now
  bool held;           // since then, wherever the mouse has gone
  bool released;       // just now
  bool clicked;        // released while still on it
  bool double_clicked; // pressed twice
  float hover, press;  // from 0 to 1. These follow a moment behind, for animating
} touch_t;

void ui_start_frame(wb_rect_t window, float seconds);
// Draws the open menu and the tooltip, over everything else.
void ui_finish_frame(void);
void ui_push(int number);
void ui_pop(void);

touch_t ui_touch(const char* label, wb_rect_t rect);
// Whether something is being typed or a menu is open, so letters are not shortcuts.
bool ui_is_busy(void);
// Whether the mouse is dragging any widget.
bool ui_is_held(void);
// Whether a finger has stayed in place long enough to pick up what it is on. After that it
// drags instead of scrolling.
bool ui_is_long_press(void);
// Forgets the press, so that it does not click anything.
void ui_let_go(void);
// Whether the window is the size of a phone, and whether it is on its side.
bool ui_is_compact(void);
bool ui_is_landscape(void);
// The text being typed or NULL, for the keyboard on a screen.
const char* ui_typing(void);
void ui_set_typing(const char* text);
void ui_finish_typing(void);
// Puts a sheet in front of everything drawn so far. Later widgets are in front of it.
void ui_cover(wb_rect_t window);

// ---- Widgets ----

typedef enum { BUTTON_NORMAL, BUTTON_BRIGHT, BUTTON_DANGER, BUTTON_BARE } button_style_t;

void ui_text(wb_rect_t rect, const char* text, wb_colour_t colour);
void ui_heading(wb_rect_t rect, const char* text);
bool ui_button(wb_rect_t rect, icon_t icon, const char* label, button_style_t style);
// The label is only a tooltip. A button that is on is highlighted.
bool ui_icon_button(wb_rect_t rect, icon_t icon, const char* label, bool on);
// A button that cannot be used now. These look right and do nothing.
void ui_button_off(wb_rect_t rect, icon_t icon, const char* label);
void ui_icon_button_off(wb_rect_t rect, icon_t icon, const char* label);
bool ui_switch(wb_rect_t rect, const char* label, bool* on);

// These return true when the value has changed. Drag a number sideways to change it, or
// click it to type. Each step is one point of dragging.
typedef struct {
  float step, lowest, highest;
  int decimals;
  const char* unit;
} number_style_t;
bool ui_number(wb_rect_t rect, const char* label, float* value, const number_style_t* style);
// True once typing is finished. Escape puts back what was there.
bool ui_text_field(wb_rect_t rect, const char* label, char* text, int size, const char* hint);
// Puts the cursor in the text field with this label, wherever it is next drawn.
void ui_focus(const char* label);

// Whether this is inside the area that is scrolled into view. Long lists can skip the rows that are not.
bool ui_is_in_sight(wb_rect_t rect);

// Whether the choices with this label are open. Nothing else needs the items.
bool ui_choice_is_open(const char* label);
// Opens a list of choices, and returns the one that was chosen or -1.
int ui_choice(wb_rect_t rect, const char* label, const char* shown, const char* const* items, int count);
int ui_menu_button(wb_rect_t rect, icon_t icon, const char* label, const char* const* items, int count);

// Shows an explanation if the mouse rests on the last widget.
void ui_tip(const char* text);

// Everything between these can be scrolled up and down. Returns the area to draw in, which
// is moved by the scrolling and as tall as the content.
wb_rect_t ui_start_scroll(wb_rect_t rect, const char* label, float content_height);
void ui_finish_scroll(void);
// Scrolls an area so that this part of it can be seen. Distances are from the top.
void ui_scroll_to(const char* label, float top, float height);
// Whether scrolling should go to this area, because the mouse is over it and nothing is in
// front. Areas in front have to ask later than those behind.
bool ui_takes_scroll(const char* label, wb_rect_t rect);

typedef enum {
  CURSOR_ARROW,
  CURSOR_HAND,
  CURSOR_TEXT,
  CURSOR_SIDEWAYS,
  CURSOR_UPRIGHT,
  CURSOR_CROSS
} cursor_t;
void ui_set_cursor(cursor_t cursor);
cursor_t ui_get_cursor(void);

// ---- For scripts ----

// Finds something that was drawn in the last frame.
bool ui_find(const char* label, wb_rect_t* rect);

#endif
