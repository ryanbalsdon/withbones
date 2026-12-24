// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#include <withbones/mesh.h>
#include "opengl.h"
#include <withbones/types.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

struct wb_mesh {
  float* positions;   // x, y and z
  float* coordinates; // u and v in the texture
  float* colours;     // red, green, blue and alpha, already multiplied by alpha
  int count, capacity;
  bool using_colours;
};

wb_mesh_t* wb_mesh_alloc(void) { return calloc(1, sizeof(wb_mesh_t)); }

wb_mesh_t* wb_mesh_reset(wb_mesh_t* self)
{
  free(self->positions);
  free(self->coordinates);
  free(self->colours);
  *self = (wb_mesh_t){0};
  return self;
}

wb_mesh_t* wb_mesh_free(wb_mesh_t* self)
{
  wb_mesh_reset(self);
  free(self);
  return NULL;
}

int wb_mesh_vertex_count(const wb_mesh_t* self) { return self->count; }

const float* wb_mesh_get_tex_coord_buffer(const wb_mesh_t* self) { return self->coordinates; }

const float* wb_mesh_get_colour_buffer(const wb_mesh_t* self) { return self->colours; }

const float* wb_mesh_get_vertex_buffer(const wb_mesh_t* self) { return self->positions; }

static bool grow(float** array, size_t floats)
{
  float* bigger = realloc(*array, floats * sizeof(float));
  if (bigger) *array = bigger;
  return bigger != NULL;
}

bool wb_mesh_increase_capacity_to(wb_mesh_t* self, int new_capacity)
{
  if (new_capacity <= self->capacity) return true;
  size_t vertices = new_capacity;
  if (!grow(&self->positions, 3 * vertices) || !grow(&self->coordinates, 2 * vertices) ||
      !grow(&self->colours, 4 * vertices))
    return false;
  self->capacity = new_capacity;
  return true;
}

void wb_mesh_begin_compiling(wb_mesh_t* self) { self->count = 0; }
void wb_mesh_end_compiling(wb_mesh_t* self) {}

bool wb_mesh_add_vertices(wb_mesh_t* self, const float* vertices, const float* tex, const float* colours,
                          int count)
{
  if (count <= 0) return true;
  // Doubling the room keeps a mesh that is built in small pieces fast.
  int needed = self->count + count, doubled = self->capacity * 2;
  if (needed > self->capacity && !wb_mesh_increase_capacity_to(self, needed > doubled ? needed : doubled))
    return false;

  memcpy(self->positions + 3 * self->count, vertices, 3 * count * sizeof(float));
  memcpy(self->coordinates + 2 * self->count, tex, 2 * count * sizeof(float));
  static const float white[] = {1, 1, 1, 1};
  for (int i = 0; i < count; i++)
  {
    const float* source = colours ? colours + 4 * i : white;
    float* target = self->colours + 4 * (self->count + i);
    float alpha = source[3];
    for (int j = 0; j < 3; j++) target[j] = source[j] * (alpha < 1 ? alpha : 1);
    target[3] = alpha;
  }
  if (colours) self->using_colours = true;
  self->count += count;
  return true;
}

void wb_mesh_render_with_tex_id(wb_mesh_t* self, int texture_id)
{
  int bound_texture = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound_texture);
  if (texture_id != bound_texture) glBindTexture(GL_TEXTURE_2D, texture_id);

  glVertexPointer(3, GL_FLOAT, 0, self->positions);
  glTexCoordPointer(2, GL_FLOAT, 0, self->coordinates);
  if (self->using_colours)
  {
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_FLOAT, 0, self->colours);
  }
  glDrawArrays(GL_TRIANGLES, 0, self->count);
  if (self->using_colours) glDisableClientState(GL_COLOR_ARRAY);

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

  for (int first = 0; first + 2 < self->count; first += 3)
  {
    corner_t corners[3];
    for (int i = 0; i < 3; i++)
    {
      const float* position = self->positions + 3 * (first + i);
      const float* tex = self->coordinates + 2 * (first + i);
      corners[i] = (corner_t){(position[0] - rect.origin.x) * columns / rect.size.width,
                              (position[1] - rect.origin.y) * rows / rect.size.height, tex[0], tex[1],
                              self->colours + 4 * (first + i)};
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
  if (self->count == 0) return wb_rect(0, 0, 0, 0);
  float left = INFINITY, right = -INFINITY, bottom = INFINITY, top = -INFINITY;
  for (int i = 0; i < self->count; i++)
  {
    const float* position = self->positions + 3 * i;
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
