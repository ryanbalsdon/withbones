#ifndef WB_MESH_H
#define WB_MESH_H

/*
 *    Copyright 2012 Ryan Balsdon
 *
 *    This file is part of the WithBones libraries.
 *
 *    WithBones is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation, either version 3 of the License, or
 *    (at your option) any later version.
 *
 *    WithBones is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with WithBones.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 wb_mesh
 Sprite Data

 This is a helper class for wb_sprite_t. It's also used as a helper class
 for the particle rendering. It's used to create a mesh out of a list of
 triangles.
  */

#include <withbones/texture.h>

typedef struct wb_mesh wb_mesh_t;

wb_mesh_t* wb_mesh_alloc(void);
wb_mesh_t* wb_mesh_reset(wb_mesh_t* self);
wb_mesh_t* wb_mesh_free(wb_mesh_t* self);

// Borrowed buffers contain XYZ, UV and premultiplied RGBA values, valid until the next mesh update.
int wb_mesh_vertex_count(const wb_mesh_t* self);
const float* wb_mesh_get_vertex_buffer(const wb_mesh_t* self);
const float* wb_mesh_get_tex_coord_buffer(const wb_mesh_t* self);
const float* wb_mesh_get_colour_buffer(const wb_mesh_t* self);

void wb_mesh_begin_compiling(wb_mesh_t* self);
void wb_mesh_end_compiling(wb_mesh_t* self);

// Colours have separate alpha here. The mesh stores them premultiplied.
void wb_mesh_add_vertices(wb_mesh_t* self, float* vertices, float* tex, float* colours, int count);
// Adds two triangles that show the whole texture.
void wb_mesh_add_rect(wb_mesh_t* self, wb_rect_t rect, const float colour[4]);

// The smallest rectangle around every vertex.
wb_rect_t wb_mesh_bounds(const wb_mesh_t* self);

void wb_mesh_render_wireframe(wb_mesh_t* self);
void wb_mesh_render_with_tex_id(wb_mesh_t* self, int texture_id);

// Draws into width * height RGBA floats without OpenGL. Colours are
// premultiplied by alpha. The pixel at (x, y) starts at data[4 * (x * height + y)],
// with y pointing up. wb_mesh_render_to_data shows one unit from bottom to top.
void wb_mesh_render_to_data(wb_mesh_t* self, float* data, wb_size_t size, wb_texture_t* texture);
void wb_mesh_render_rect_to_data(wb_mesh_t* self, wb_rect_t rect, float* data, wb_size_t size,
                                 wb_image_t image);

void wb_mesh_change_capacity_to(wb_mesh_t* self, int new_capacity);
void wb_mesh_increase_capacity_to(wb_mesh_t* self, int new_capacity);

#endif /* WB_MESH_H */
