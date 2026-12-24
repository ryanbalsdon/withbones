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

#include <withbones/mesh.h>
#include "opengl.h"
#include <withbones/types.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>

struct wb_mesh {
  float* vertex_array;
  float* tex_array;
  float* colour_array;
  int current_array_index;
  int array_capacity;

  int using_colours;
};

wb_mesh_t* wb_mesh_alloc(void)
{
  wb_mesh_t* self = (wb_mesh_t*)calloc(1, sizeof(wb_mesh_t));
  return self;
}
wb_mesh_t* wb_mesh_reset(wb_mesh_t* self)
{
  if (self->array_capacity > 0)
  {
    free(self->vertex_array);
    free(self->tex_array);
    free(self->colour_array);
  }

  self->array_capacity = 0;
  self->vertex_array = NULL;
  self->tex_array = NULL;
  self->colour_array = NULL;
  self->current_array_index = 0;
  self->using_colours = NO;

  return self;
}
wb_mesh_t* wb_mesh_free(wb_mesh_t* self)
{
  wb_mesh_reset(self);
  free(self);
  return NULL;
}

int wb_mesh_vertex_count(const wb_mesh_t* self) { return self->current_array_index; }

const float* wb_mesh_get_tex_coord_buffer(const wb_mesh_t* self) { return self->tex_array; }

const float* wb_mesh_get_colour_buffer(const wb_mesh_t* self) { return self->colour_array; }

const float* wb_mesh_get_vertex_buffer(const wb_mesh_t* self) { return self->vertex_array; }

void wb_mesh_increase_capacity_to(wb_mesh_t* self, int new_capacity)
{
  if (new_capacity > self->array_capacity) wb_mesh_change_capacity_to(self, new_capacity);
}

void wb_mesh_change_capacity_to(wb_mesh_t* self, int new_capacity)
{

  if (new_capacity <= self->array_capacity) return;
  float* new_vertex_array = (float*)malloc(new_capacity * 3 * sizeof(float));
  float* new_tex_array = (float*)malloc(new_capacity * 2 * sizeof(float));
  float* new_colour_array = (float*)malloc(new_capacity * 4 * sizeof(float));

  if (new_capacity >= self->array_capacity)
  {
    for (int i = 0; i < self->array_capacity; i++)
    {
      for (int j = i * 3; j < (i + 1) * 3; j++) new_vertex_array[j] = self->vertex_array[j];
      for (int j = i * 2; j < (i + 1) * 2; j++) new_tex_array[j] = self->tex_array[j];
      for (int j = i * 4; j < (i + 1) * 4; j++) new_colour_array[j] = self->colour_array[j];
    }
  }

  if (self->array_capacity > 0)
  {
    free(self->vertex_array);
    free(self->tex_array);
    free(self->colour_array);
  }

  self->array_capacity = new_capacity;
  self->tex_array = new_tex_array;
  self->colour_array = new_colour_array;
  self->vertex_array = new_vertex_array;
}

void wb_mesh_begin_compiling(wb_mesh_t* self) { self->current_array_index = 0; }
void wb_mesh_end_compiling(wb_mesh_t* self) {}

void wb_mesh_add_vertices(wb_mesh_t* self, float* vertices, float* tex, float* colours, int count)
{
  if (self->current_array_index + count > self->array_capacity)
    wb_mesh_change_capacity_to(self, self->current_array_index + count);

  int index2 = self->current_array_index * 2;
  int index3 = index2 + self->current_array_index;
  int index4 = index3 + self->current_array_index;

  float* vertex_array_at3 = &self->vertex_array[index3];
  float* tex_array_at2 = &self->tex_array[index2];
  float* colour_array_at4 = &self->colour_array[index4];

  for (int i = 0; i < count; i++)
  {
    int i2 = i * 2;
    int i3 = i2 + i;
    int i4 = i3 + i;
    for (int j = i3; j < i3 + 3; j++) vertex_array_at3[j] = vertices[j];
    for (int j = i2; j < i2 + 2; j++) tex_array_at2[j] = tex[j];
    if (colours != nil)
    {
      self->using_colours = YES;
      int alpha_index = i4 + 3;
      if (colours[alpha_index] < 1.0f)
      {
        for (int j = i4; j < alpha_index; j++) colour_array_at4[j] = colours[j] * colours[alpha_index];
        colour_array_at4[alpha_index] = colours[alpha_index];
      }
      else
        for (int j = i4; j < i4 + 4; j++) colour_array_at4[j] = colours[j];
    }
    else
      for (int j = i4; j < i4 + 4; j++) colour_array_at4[j] = 1.0f;
  }
  self->current_array_index += count;
}

void wb_mesh_render_with_tex_id(wb_mesh_t* self, int texture_id)
{
  int bound_texture = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound_texture);
  if (texture_id != bound_texture) glBindTexture(GL_TEXTURE_2D, texture_id);

  glVertexPointer(3, GL_FLOAT, 0, self->vertex_array);
  glTexCoordPointer(2, GL_FLOAT, 0, self->tex_array);
  if (self->using_colours)
  {
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_FLOAT, 0, self->colour_array);
    glDrawArrays(GL_TRIANGLES, 0, self->current_array_index);
    glDisableClientState(GL_COLOR_ARRAY);
  }
  else
    glDrawArrays(GL_TRIANGLES, 0, self->current_array_index);

  int gl_error = glGetError();
  if (gl_error) printf("GL Error in wb_mesh_render_with_tex_id: 0x%x\n", gl_error);
}

#if TARGET_OS_MAC && !TARGET_OS_IPHONE
// glPolygonMode is not defined in opengl ES so a different way to render wireframe is needed
void wb_mesh_render_wireframe(wb_mesh_t* self)
{

  glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
  wb_mesh_render_with_tex_id(self, 0);
  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

  int gl_error = glGetError();
  if (gl_error) printf("GL Error in wb_mesh_render_wireframe: 0x%x\n", gl_error);
}

#else
void wb_mesh_render_wireframe(wb_mesh_t* self)
{
  printf("wb_mesh_render_wireframe not implemented in iOS\n");
}
#endif

// ---- Software rendering ----
//
// Draws into a grid of RGBA floats, one column after another from the bottom
// up. Colours are premultiplied by alpha and blend like the OpenGL path.

typedef struct {
  float x, y, u, v;
  const float* colour;
} corner_t;

// Positive when (x, y) lies to the left of the line from a to b. Always
// measured from the lower end, so two triangles sharing an edge agree exactly.
static float side_of(const corner_t* a, const corner_t* b, float x, float y)
{
  if (b->y < a->y || (b->y == a->y && b->x < a->x)) return -side_of(b, a, x, y);
  return (b->x - a->x) * (y - a->y) - (b->y - a->y) * (x - a->x);
}

// A point exactly on an edge belongs only to the triangle below or to the
// right of it, so neighbours never both draw it.
static bool is_inside(const corner_t* a, const corner_t* b, float side)
{
  bool owns_edge = b->y < a->y || (b->y == a->y && b->x < a->x);
  return side > 0 || (side == 0 && owns_edge);
}

static int clamped_index(float position, int count)
{
  return (int)fminf(fmaxf(position * count, 0), count - 1);
}

static void sample_image(wb_image_t image, float u, float v, float rgba[4])
{
  int column = clamped_index(u, image.width), row = clamped_index(v, image.height);
  const unsigned char* pixel = image.pixels + 4 * (row * image.width + column);
  rgba[3] = pixel[3] / 255.0f;
  for (int i = 0; i < 3; i++) rgba[i] = pixel[i] / 255.0f * rgba[3];
}

static void draw_triangle(corner_t a, corner_t b, corner_t c, float* data, int columns, int rows,
                          wb_image_t image)
{
  float area = side_of(&a, &b, c.x, c.y);
  if (area == 0) return;
  if (area < 0)
  {
    corner_t swap = b;
    b = c;
    c = swap;
    area = -area;
  }
  int left = (int)fmaxf(floorf(fminf(a.x, fminf(b.x, c.x))), 0);
  int bottom = (int)fmaxf(floorf(fminf(a.y, fminf(b.y, c.y))), 0);
  int right = (int)fminf(ceilf(fmaxf(a.x, fmaxf(b.x, c.x))), columns);
  int top = (int)fminf(ceilf(fmaxf(a.y, fmaxf(b.y, c.y))), rows);

  for (int column = left; column < right; column++)
  {
    for (int row = bottom; row < top; row++)
    {
      float x = column + 0.5f, y = row + 0.5f;
      float side_ab = side_of(&a, &b, x, y), side_bc = side_of(&b, &c, x, y), side_ca = side_of(&c, &a, x, y);
      if (!is_inside(&a, &b, side_ab) || !is_inside(&b, &c, side_bc) || !is_inside(&c, &a, side_ca)) continue;

      // How close the point is to each corner.
      float near_a = side_bc / area, near_b = side_ca / area, near_c = side_ab / area;
      float source[4] = {1, 1, 1, 1};
      if (image.pixels)
        sample_image(image, near_a * a.u + near_b * b.u + near_c * c.u,
                     near_a * a.v + near_b * b.v + near_c * c.v, source);
      for (int i = 0; i < 4; i++)
        source[i] *= near_a * a.colour[i] + near_b * b.colour[i] + near_c * c.colour[i];

      float* target = data + 4 * (column * rows + row);
      float show_through = 1 - source[3];
      for (int i = 0; i < 4; i++) target[i] = source[i] + target[i] * show_through;
    }
  }
}

void wb_mesh_render_rect_to_data(wb_mesh_t* self, wb_rect_t rect, float* data, wb_size_t size,
                                 wb_image_t image)
{
  int columns = (int)size.width, rows = (int)size.height;
  for (int i = 0; i < columns * rows * 4; i++) data[i] = 0;
  if (rect.size.width <= 0 || rect.size.height <= 0) return;

  for (int first = 0; first + 2 < self->current_array_index; first += 3)
  {
    corner_t corners[3];
    for (int i = 0; i < 3; i++)
    {
      const float* position = self->vertex_array + 3 * (first + i);
      const float* tex = self->tex_array + 2 * (first + i);
      corners[i] = (corner_t){(position[0] - rect.origin.x) * columns / rect.size.width,
                              (position[1] - rect.origin.y) * rows / rect.size.height, tex[0], tex[1],
                              self->colour_array + 4 * (first + i)};
    }
    draw_triangle(corners[0], corners[1], corners[2], data, columns, rows, image);
  }
}

void wb_mesh_render_to_data(wb_mesh_t* self, float* data, wb_size_t size, wb_texture_t* texture)
{
  wb_rect_t visible = wb_rect(0, 0, size.width / size.height, 1);
  wb_mesh_render_rect_to_data(self, visible, data, size, wb_texture_get_image(texture));
}

wb_rect_t wb_mesh_bounds(const wb_mesh_t* self)
{
  if (self->current_array_index == 0) return wb_rect(0, 0, 0, 0);
  float left = INFINITY, right = -INFINITY, bottom = INFINITY, top = -INFINITY;
  for (int i = 0; i < self->current_array_index; i++)
  {
    const float* position = self->vertex_array + 3 * i;
    left = fminf(left, position[0]);
    right = fmaxf(right, position[0]);
    bottom = fminf(bottom, position[1]);
    top = fmaxf(top, position[1]);
  }
  return wb_rect(left, bottom, right - left, top - bottom);
}

void wb_mesh_add_rect(wb_mesh_t* self, wb_rect_t rect, const float colour[4])
{
  float left = rect.origin.x, right = left + rect.size.width;
  float bottom = rect.origin.y, top = bottom + rect.size.height;
  // Images are stored from the top down, so v is 1 at the bottom.
  // clang-format off
  float vertices[] = {left,bottom,0, right,bottom,0, left,top,0,  left,top,0, right,bottom,0, right,top,0};
  float coordinates[] = {0,1, 1,1, 0,0,  0,0, 1,1, 1,0};
  // clang-format on
  float colours[6][4];
  for (int i = 0; i < 6; i++)
    for (int j = 0; j < 4; j++) colours[i][j] = colour[j];
  wb_mesh_add_vertices(self, vertices, coordinates, colours[0], 6);
}
