// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See LICENSE.

// How a mesh works
//
// A mesh is a list of triangles, stored in three arrays. Every three
// corners make a triangle, and later ones are drawn on top. Everything the library
// draws ends up in one through wb_mesh_add_vertices.
//
// opengl.c draws meshes on the screen. wb_mesh_render_rect_to_data draws them into
// memory instead, which is how a sprite is blown into coloured pieces.

#include <withbones/mesh.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct wb_mesh {
  // One of each for every corner. OpenGL reads them straight from here.
  wb_vertex_t* positions;
  wb_uv_t* uvs;
  wb_colour_t* colours; // already multiplied by alpha
  int count, capacity;
};

// One corner of a triangle, measured in pixels.
typedef struct {
  float x, y;
  wb_uv_t uv;
  wb_colour_t colour;
} corner_t;

// One side of a triangle. It is always measured from its lower end, so two triangles that
// share one agree exactly.
typedef struct {
  float x, y;           // the lower end
  float width, height;  // from there to the upper end
  float inwards;        // 1 if the triangle is to the left of it, or -1 if to the right
  bool owns_its_pixels; // whether a point exactly on it belongs to the triangle
} edge_t;

static void draw_triangle(corner_t a, corner_t b, corner_t c, float* data, int columns, int rows,
                          wb_image_t image);
static void draw_pixel(const corner_t* a, const corner_t* b, const corner_t* c, const float nearness[3],
                       wb_image_t image, float pixel[4]);
static float mix(const float nearness[3], float a, float b, float c);
static edge_t edge_between(const corner_t* a, const corner_t* b);
static float distance_inside(const edge_t* edge, float x, float y);
static bool is_inside(const edge_t* edge, float distance);
static wb_colour_t sample_image(wb_image_t image, float u, float v);
static int clamped_index(float position, int count);
static wb_colour_t premultiplied(wb_colour_t colour);

// ---- Create and free ----

wb_mesh_t* wb_mesh_alloc(void)
{
  return calloc(1, sizeof(wb_mesh_t));
}

wb_mesh_t* wb_mesh_free(wb_mesh_t* self)
{
  if (self == NULL) return NULL;
  free(self->positions);
  free(self->uvs);
  free(self->colours);
  free(self);
  return NULL;
}

// ---- Build ----

bool wb_mesh_add_vertices(wb_mesh_t* self, const wb_vertex_t* positions, const wb_uv_t* uvs,
                          const wb_colour_t* colours, int count)
{
  if (count <= 0) return true;
  // Doubling the room keeps a mesh that is built in small pieces fast.
  int needed = self->count + count, doubled = self->capacity * 2;
  if (needed > self->capacity)
  {
    if (!wb_mesh_increase_capacity_to(self, needed > doubled ? needed : doubled)) return false;
  }

  const wb_colour_t white = {1, 1, 1, 1};
  memcpy(self->positions + self->count, positions, count * sizeof(*positions));
  memcpy(self->uvs + self->count, uvs, count * sizeof(*uvs));
  for (int i = 0; i < count; i++)
    self->colours[self->count + i] = colours != NULL ? premultiplied(colours[i]) : white;
  self->count += count;
  return true;
}

void wb_mesh_add_rect(wb_mesh_t* self, wb_rect_t rect, wb_colour_t colour)
{
  float left = rect.origin.x, right = left + rect.size.width;
  float bottom = rect.origin.y, top = bottom + rect.size.height;
  const wb_vertex_t lower_left = wb_vertex_xy(left, bottom), lower_right = wb_vertex_xy(right, bottom);
  const wb_vertex_t upper_left = wb_vertex_xy(left, top), upper_right = wb_vertex_xy(right, top);
  const wb_vertex_t positions[6] = {lower_left, lower_right, upper_left,
                                    upper_left, lower_right, upper_right};
  // Images are stored from the top down, so v is 1 at the bottom.
  const wb_uv_t uvs[6] = {{0, 1}, {1, 1}, {0, 0}, {0, 0}, {1, 1}, {1, 0}};
  const wb_colour_t colours[6] = {colour, colour, colour, colour, colour, colour};
  wb_mesh_add_vertices(self, positions, uvs, colours, 6);
}

void wb_mesh_remove_vertices(wb_mesh_t* self)
{
  self->count = 0;
}

bool wb_mesh_increase_capacity_to(wb_mesh_t* self, int new_capacity)
{
  if (new_capacity <= self->capacity) return true;
  // Each array that does grow is kept, even if a later one cannot.
  wb_vertex_t* positions = realloc(self->positions, new_capacity * sizeof(*positions));
  if (positions == NULL) return false;
  self->positions = positions;
  wb_uv_t* uvs = realloc(self->uvs, new_capacity * sizeof(*uvs));
  if (uvs == NULL) return false;
  self->uvs = uvs;
  wb_colour_t* colours = realloc(self->colours, new_capacity * sizeof(*colours));
  if (colours == NULL) return false;
  self->colours = colours;
  self->capacity = new_capacity;
  return true;
}

// ---- Read ----

int wb_mesh_vertex_count(const wb_mesh_t* self)
{
  return self->count;
}

const wb_vertex_t* wb_mesh_get_positions(const wb_mesh_t* self)
{
  return self->positions;
}

const wb_uv_t* wb_mesh_get_uvs(const wb_mesh_t* self)
{
  return self->uvs;
}

const wb_colour_t* wb_mesh_get_colours(const wb_mesh_t* self)
{
  return self->colours;
}

wb_rect_t wb_mesh_bounds(const wb_mesh_t* self)
{
  if (self->count == 0) return wb_rect(0, 0, 0, 0);
  float left = INFINITY, right = -INFINITY, bottom = INFINITY, top = -INFINITY;
  for (int i = 0; i < self->count; i++)
  {
    const wb_vertex_t position = self->positions[i];
    left = fminf(left, position.x);
    right = fmaxf(right, position.x);
    bottom = fminf(bottom, position.y);
    top = fmaxf(top, position.y);
  }
  return wb_rect(left, bottom, right - left, top - bottom);
}

// ---- Software rendering ----
//
// Draws into a grid of RGBA floats, one column after another from the bottom
// up. Colours are premultiplied by alpha and blend like the OpenGL path.

void wb_mesh_render_rect_to_data(wb_mesh_t* self, wb_rect_t rect, float* data, wb_size_t size,
                                 wb_image_t image)
{
  int columns = (int)size.width, rows = (int)size.height;
  for (int i = 0; i < columns * rows * 4; i++)
    data[i] = 0;
  if (rect.size.width <= 0 || rect.size.height <= 0) return;

  for (int first = 0; first + 2 < self->count; first += 3)
  {
    corner_t corners[3];
    for (int i = 0; i < 3; i++)
    {
      const wb_vertex_t position = self->positions[first + i];
      corners[i].x = (position.x - rect.origin.x) * columns / rect.size.width;
      corners[i].y = (position.y - rect.origin.y) * rows / rect.size.height;
      corners[i].uv = self->uvs[first + i];
      corners[i].colour = self->colours[first + i];
    }
    draw_triangle(corners[0], corners[1], corners[2], data, columns, rows, image);
  }
}

// ---- Helpers for software rendering ----

static void draw_triangle(corner_t a, corner_t b, corner_t c, float* data, int columns, int rows,
                          wb_image_t image)
{
  const edge_t base = edge_between(&a, &b);
  float area = distance_inside(&base, c.x, c.y);
  if (area == 0) return;
  if (area < 0)
  {
    corner_t swap = b;
    b = c;
    c = swap;
    area = -area;
  }
  // Work out the edges once, not for every pixel.
  const edge_t ab = edge_between(&a, &b), bc = edge_between(&b, &c), ca = edge_between(&c, &a);
  int left = (int)fmaxf(floorf(fminf(a.x, fminf(b.x, c.x))), 0);
  int bottom = (int)fmaxf(floorf(fminf(a.y, fminf(b.y, c.y))), 0);
  int right = (int)fminf(ceilf(fmaxf(a.x, fmaxf(b.x, c.x))), columns);
  int top = (int)fminf(ceilf(fmaxf(a.y, fmaxf(b.y, c.y))), rows);

  for (int column = left; column < right; column++)
  {
    for (int row = bottom; row < top; row++)
    {
      float x = column + 0.5f, y = row + 0.5f;
      float from_ab = distance_inside(&ab, x, y);
      if (!is_inside(&ab, from_ab)) continue;
      float from_bc = distance_inside(&bc, x, y);
      if (!is_inside(&bc, from_bc)) continue;
      float from_ca = distance_inside(&ca, x, y);
      if (!is_inside(&ca, from_ca)) continue;

      // How close the point is to each corner. They add up to 1.
      const float nearness[3] = {from_bc / area, from_ca / area, from_ab / area};
      draw_pixel(&a, &b, &c, nearness, image, data + 4 * (column * rows + row));
    }
  }
}

// Mixes the three corners, and draws the result over what is already there.
static void draw_pixel(const corner_t* a, const corner_t* b, const corner_t* c, const float nearness[3],
                       wb_image_t image, float pixel[4])
{
  wb_colour_t colour = {1, 1, 1, 1};
  if (image.pixels != NULL)
    colour = sample_image(image, mix(nearness, a->uv.u, b->uv.u, c->uv.u),
                          mix(nearness, a->uv.v, b->uv.v, c->uv.v));
  colour.red *= mix(nearness, a->colour.red, b->colour.red, c->colour.red);
  colour.green *= mix(nearness, a->colour.green, b->colour.green, c->colour.green);
  colour.blue *= mix(nearness, a->colour.blue, b->colour.blue, c->colour.blue);
  colour.alpha *= mix(nearness, a->colour.alpha, b->colour.alpha, c->colour.alpha);

  float show_through = 1 - colour.alpha;
  pixel[0] = colour.red + pixel[0] * show_through;
  pixel[1] = colour.green + pixel[1] * show_through;
  pixel[2] = colour.blue + pixel[2] * show_through;
  pixel[3] = colour.alpha + pixel[3] * show_through;
}

static float mix(const float nearness[3], float a, float b, float c)
{
  return nearness[0] * a + nearness[1] * b + nearness[2] * c;
}

// The triangle is to the left when going from a to b.
static edge_t edge_between(const corner_t* a, const corner_t* b)
{
  // A point exactly on an edge belongs only to the triangle below or to the right of it, so
  // neighbours never both draw it.
  bool goes_down = b->y < a->y || (b->y == a->y && b->x < a->x);
  const corner_t *lower = goes_down ? b : a, *upper = goes_down ? a : b;
  return (edge_t){.x = lower->x,
                  .y = lower->y,
                  .width = upper->x - lower->x,
                  .height = upper->y - lower->y,
                  .inwards = goes_down ? -1 : 1,
                  .owns_its_pixels = goes_down};
}

// Negative when the point is outside. It is multiplied by the edge's length, so it is also
// twice the area of the triangle between the edge and the point.
static float distance_inside(const edge_t* edge, float x, float y)
{
  return edge->inwards * (edge->width * (y - edge->y) - edge->height * (x - edge->x));
}

static bool is_inside(const edge_t* edge, float distance)
{
  return distance > 0 || (distance == 0 && edge->owns_its_pixels);
}

// Uses the edge for places outside the image. The result is multiplied by alpha.
static wb_colour_t sample_image(wb_image_t image, float u, float v)
{
  int column = clamped_index(u, image.width), row = clamped_index(v, image.height);
  const unsigned char* pixel = image.pixels + 4 * (row * image.width + column);
  const wb_colour_t colour = {pixel[0] / 255.0f, pixel[1] / 255.0f, pixel[2] / 255.0f, pixel[3] / 255.0f};
  return premultiplied(colour);
}

static int clamped_index(float position, int count)
{
  return (int)fminf(fmaxf(position * count, 0), count - 1);
}

// ---- Other helpers ----

static wb_colour_t premultiplied(wb_colour_t colour)
{
  float strength = colour.alpha < 1 ? colour.alpha : 1;
  return (wb_colour_t){colour.red * strength, colour.green * strength, colour.blue * strength, colour.alpha};
}
