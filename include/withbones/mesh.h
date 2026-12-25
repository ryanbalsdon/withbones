// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_MESH_H
#define WB_MESH_H

// A list of triangles to draw, each with positions, a place in the texture and colours.

#include <withbones/texture.h>

typedef struct wb_mesh wb_mesh_t;

wb_mesh_t* wb_mesh_alloc(void);
wb_mesh_t* wb_mesh_free(wb_mesh_t* self);

// Borrowed buffers contain XYZ, UV and premultiplied RGBA values, valid until the next mesh update.
int wb_mesh_vertex_count(const wb_mesh_t* self);
const float* wb_mesh_get_vertex_buffer(const wb_mesh_t* self);
const float* wb_mesh_get_tex_coord_buffer(const wb_mesh_t* self);
const float* wb_mesh_get_colour_buffer(const wb_mesh_t* self);

// Removes every vertex but keeps the memory, so a mesh can be rebuilt every frame.
void wb_mesh_clear(wb_mesh_t* self);

// Colours have separate alpha here. The mesh stores them premultiplied. NULL colours
// mean white. Returns false and adds nothing if memory runs out.
bool wb_mesh_add_vertices(wb_mesh_t* self, const float* vertices, const float* tex, const float* colours,
                          int count);
// Adds two triangles that show the whole texture.
void wb_mesh_add_rect(wb_mesh_t* self, wb_rect_t rect, const float colour[4]);

// The smallest rectangle around every vertex.
wb_rect_t wb_mesh_bounds(const wb_mesh_t* self);

#ifndef WB_MESH_ONLY
// Needs a current OpenGL context.
void wb_mesh_render_with_tex_id(wb_mesh_t* self, int texture_id);
#endif

// Draws into width * height RGBA floats without OpenGL. Colours are
// premultiplied by alpha. The pixel at (x, y) starts at data[4 * (x * height + y)],
// with y pointing up. The rectangle is the part of the mesh to show.
void wb_mesh_render_rect_to_data(wb_mesh_t* self, wb_rect_t rect, float* data, wb_size_t size,
                                 wb_image_t image);

// Makes room ahead of time. Returns false if memory runs out.
bool wb_mesh_increase_capacity_to(wb_mesh_t* self, int new_capacity);

#endif
