#ifndef EDITOR_INPUT_H
#define EDITOR_INPUT_H

// What the mouse and keyboard did since the last frame.
//
// Events wait in a queue, and each frame takes some of them. A frame never sees more than
// one press or release of a mouse button, or one key, so even the fastest is noticed. A script
// can add events to the same queue, which is how the editor is tested.

#include <GLFW/glfw3.h>
#include <stdbool.h>
#include <withbones/types.h>

typedef struct {
  wb_point_t mouse; // in points, from the lower left of the window
  wb_point_t moved; // since the last frame
  bool down, pressed, released;
  bool panning; // with the middle or right button
  int clicks;   // 2 for the second press of a double click
  wb_point_t scrolled;
  bool shift, control, alt; // control is also the command key of a Mac
  bool space;               // held down
  char text[32];            // typed, as UTF-8
  bool is_touch;            // a finger or pencil is used instead of a mouse
  float reach;              // how much further away a handle can be grabbed
} input_t;

extern input_t input;

void input_listen(GLFWwindow* window);
// Call this before anything looks at the input.
void input_start_frame(void);
// Whether a key was pressed, or repeated because it is held. Only the first to ask is told.
bool input_take_key(int key);
// Forgets every key and letter, when something else should not see them.
void input_take_all_keys(void);

// ---- Pretend that something happened ----

void input_set_touch(bool is_touch);
void input_add_move(wb_point_t mouse);
void input_add_button(int button, bool down);
void input_add_key(int key, int modifiers, bool down);
void input_add_letter(unsigned int letter);
void input_add_scroll(float x, float y);
bool input_is_waiting(void);

#endif
