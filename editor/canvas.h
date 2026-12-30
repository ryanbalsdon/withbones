#ifndef EDITOR_CANVAS_H
#define EDITOR_CANVAS_H

// The main surface, in the middle of the window. It can be panned and zoomed.
//
// It shows the picture for cutting, or the sprite for posing. Those are in cut.c and
// pose.c. Both work in the sprite's own units, where the picture is 1 wide.

#include "project.h"
#include "ui.h"

void canvas_run(wb_rect_t area);
// Shows everything again, after a different sprite or picture is opened.
void canvas_reset_views(void);
// Two fingers move and zoom the view. The place is between them.
void canvas_pinch(wb_point_t at, wb_point_t moved, float zoom);

// ---- For cut.c and pose.c ----

wb_point_t canvas_to_screen(wb_point_t point);
wb_point_t canvas_from_screen(wb_point_t point);
wb_point_t canvas_mouse(void);
// How many points one unit takes on the screen.
float canvas_zoom(void);
wb_point_t canvas_origin(void);
void canvas_draw_outline(const wb_point_t corners[4], float width, wb_colour_t colour);
// Shows a few words beside the mouse for one frame, over everything else on the surface.
void canvas_show_note(const char* text);

// These draw one side of the editor, and do what the mouse asks. The touch is on the whole
// surface. They return true if a drag that starts here should pan instead.
bool cut_run(wb_rect_t area, touch_t touch);
bool pose_run(wb_rect_t area, touch_t touch);
// Buttons that lie on top of the surface.
void cut_run_tools(wb_rect_t area);
void pose_run_tools(wb_rect_t area);
wb_rect_t cut_bounds(void);
wb_rect_t pose_bounds(void);

// Starts drawing a new piece with the next drag, or stops.
void cut_start_new_piece(void);
// The next piece cut out becomes the picture of the selected bone.
void cut_start_bone_picture(void);
bool cut_is_adding(void);
void cut_cancel(void);
void pose_cancel(void);
// Whether the mouse is on something that belongs to the selected layer, apart from its picture, or is
// dragging something.
bool pose_is_on_handle(void);
// Moves the selection by one step in a direction.
void cut_nudge(float x, float y);
void pose_nudge(float x, float y);

#endif
