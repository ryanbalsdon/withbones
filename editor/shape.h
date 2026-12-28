#ifndef EDITOR_SHAPE_H
#define EDITOR_SHAPE_H

// A piece's place in the picture, and the shape it has once it is cut out.
//
// The sprite keeps both for each corner. A place in the picture is a part of its width and
// height, whatever they are. A shape has the same units up and across, so this is the only part
// of the editor that needs to know how wide the picture is.

#include "project.h"

// Where the corners are in the picture, drawn 1 high and as wide as it should be.
void shape_get_cut(int layer, wb_point_t corners[4]);
// Changes what a corner cuts out. The shape changes with it.
void shape_move_cut_corner(int layer, int corner, wb_point_t to);
// Cuts a different part of the picture. A piece that is already in the layout keeps its shape
// and its place there. A new one has not been put anywhere yet, so it comes too.
void shape_move_cut(int layer, wb_point_t distance);

// Changes the shape and leaves the picture alone.
void shape_move_corner(int layer, int corner, wb_point_t to);
// How much larger the piece is than in the picture. It is 1 until someone scales it.
wb_vertex_t shape_get_scale(int layer);
// Whether across and up can be measured separately. A piece that is joined to others along one
// side can have only one.
bool shape_has_two_scales(int layer);
wb_vertex_t shape_get_middle(int layer);

#endif
