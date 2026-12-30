#ifndef EDITOR_POSE_H
#define EDITOR_POSE_H

// The posed sprite, for the timeline and the side panel as well as the main surface.

#include "project.h"

// Each kind of movement has its own colour everywhere.
wb_colour_t pose_colour(wb_keyframe_type_t type);
// Chooses what dragging changes. Alpha has no tool, so that leaves it as it is.
void pose_choose_tool(wb_keyframe_type_t type);
// What the current mode is editing: the layer's layout, or how far the chosen animation moves
// it from there at the current time.
wb_vertex_t pose_get(int layer, wb_keyframe_type_t type);
void pose_set(int layer, wb_keyframe_type_t type, wb_vertex_t value);
// The sprite as it is at a time, or in its layout if the mode is not animate. The layers' bones are then
// where that draw put them.
wb_mesh_t* pose_mesh(float time);
int pose_layer_at_mouse(bool behind);
// Where the last draw put the point that a layer turns around.
wb_point_t pose_pivot(int layer);
// How far the ring around it is, in points.
enum { POSE_RING_RADIUS = 58 };

#endif
