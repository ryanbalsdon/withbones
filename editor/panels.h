#ifndef EDITOR_PANELS_H
#define EDITOR_PANELS_H

// The areas around the main surface.

#include <stdbool.h>
#include <withbones/types.h>

enum { TOP_BAR_HEIGHT = 46, LAYERS_WIDTH = 226, INSPECTOR_WIDTH = 268 };

// Files, undo and the three modes.
void top_bar_run(wb_rect_t area);
// The tree of layers.
void layers_panel_run(wb_rect_t area);
// Everything about the selected layer and keyframes.
void inspector_run(wb_rect_t area);
// Animations and their keyframes.
void timeline_run(wb_rect_t area, float seconds);
// Starts typing a new name for the animation.
void timeline_rename(void);
// Where a time is across the window.
float timeline_x(float time);

#endif
