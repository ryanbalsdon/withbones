#ifndef EDITOR_LAYOUT_H
#define EDITOR_LAYOUT_H

// Changes the layout, which is how the sprite looks with nothing playing.
//
// Each of these changes one thing and keeps everything else where it was on the screen.

#include "project.h"

// Draws only the layout. Every layer's bone and outline is then where that puts it.
wb_mesh_t* layout_mesh(void);

// Gives a layer something else to turn around. The place is in the layer's shape.
void layout_move_pivot(int layer, wb_point_t to);
// Makes a piece this many times larger, around its pivot. What hangs from it stays the same
// size, and moves to stay attached.
void layout_scale(int layer, float across, float up);
// Turns and moves a layer so that its bone is here.
void layout_put(int layer, const wb_matrix_t* bone);

// Has a corner follow another layer, or its own with WB_NO_LAYER.
void layout_follow(int layer, int corner, int other, bool halfway);
// Whether a layer's corner is at one of another's. Call layout_mesh first.
bool layout_corners_touch(int layer, int corner, int other);

#endif
