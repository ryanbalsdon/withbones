// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_MESH_H
#define WB_MESH_H

// A list of triangles to draw. Each corner has a position, a place in the texture and a
// colour.

#include <withbones/matrix.h>
#include <withbones/texture.h>

typedef struct wb_mesh wb_mesh_t;

wb_mesh_t* wb_mesh_alloc(void);
wb_mesh_t* wb_mesh_free(wb_mesh_t* self);

// Removes every vertex but keeps the memory, so a mesh can be rebuilt every frame.
void wb_mesh_remove_vertices(wb_mesh_t* self);

// Every three vertices make a triangle. Colours have separate alpha here, and the mesh
// stores them premultiplied. NULL colours mean white. Returns false and adds nothing if
// memory runs out.
bool wb_mesh_add_vertices(wb_mesh_t* self, const wb_vertex_t* positions, const wb_uv_t* uvs,
                          const wb_colour_t* colours, int count);
// Adds two triangles that show the whole texture.
void wb_mesh_add_rect(wb_mesh_t* self, wb_rect_t rect, wb_colour_t colour);

// What was added, with colours premultiplied. Borrowed until the mesh changes.
int wb_mesh_vertex_count(const wb_mesh_t* self);
const wb_vertex_t* wb_mesh_get_positions(const wb_mesh_t* self);
const wb_uv_t* wb_mesh_get_uvs(const wb_mesh_t* self);
const wb_colour_t* wb_mesh_get_colours(const wb_mesh_t* self);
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
