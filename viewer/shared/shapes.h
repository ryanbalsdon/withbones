// Plain shapes, added to a mesh that is drawn without a texture.

#ifndef VIEWER_SHAPES_H
#define VIEWER_SHAPES_H

#include <withbones/mesh.h>

typedef struct {
  float rgba[4];
} colour_t;
// From a web colour such as 0xFF7561.
colour_t colour_from(unsigned hex, float alpha);

void add_ellipse(wb_mesh_t* mesh, wb_point_t centre, float radius_x, float radius_y, colour_t middle,
                 colour_t edge);
void add_rounded_rect(wb_mesh_t* mesh, wb_rect_t rect, float radius, colour_t colour);
// A band around the outside of a rounded rectangle.
void add_frame(wb_mesh_t* mesh, wb_rect_t rect, float radius, float width, colour_t colour);

#endif
