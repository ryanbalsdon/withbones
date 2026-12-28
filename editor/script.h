#ifndef EDITOR_SCRIPT_H
#define EDITOR_SCRIPT_H

// Uses the editor from a list of commands, for testing it without a person.
//
// Each line is one command. Positions are in points from the lower left of the window, and
// those of the surface commands are in the sprite's units.
//
//   open PATH             save PATH
//   click "LABEL"         double "LABEL"         hover "LABEL"
//   click-at X Y          drag X Y X Y
//   drag-in "LABEL" X Y X Y     each from 0 to 1 across the widget
//   surface-click X Y     surface-double X Y     surface-drag X Y X Y
//   seek SECONDS          drags along the ruler
//   press-key SECONDS     drag-key SECONDS SECONDS     in the selected layer's row
//   turn DEGREES          drags the ring around the selected layer
//   key ctrl+shift+z      hold alt               let-go alt
//   type WORDS            scroll X Y             wait FRAMES
//   shot FILE.png         state                  outline LAYER
//   random COUNT SEED     anything at all        quit

#include <GLFW/glfw3.h>
#include <stdbool.h>

bool script_load(const char* path);
bool script_is_running(void);
// Call this at the start of each frame. It adds to the input.
void script_run(void);
// Call this once a frame is drawn, before it is shown.
void script_finish_frame(GLFWwindow* window);
bool script_has_quit(void);

#endif
