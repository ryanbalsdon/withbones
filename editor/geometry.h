#ifndef EDITOR_GEOMETRY_H
#define EDITOR_GEOMETRY_H

// Points and bones.

#include <math.h>
#include <stdbool.h>
#include <withbones/matrix.h>

static inline wb_point_t plus(wb_point_t a, wb_point_t b)
{
  return wb_point(a.x + b.x, a.y + b.y);
}

static inline wb_point_t minus(wb_point_t a, wb_point_t b)
{
  return wb_point(a.x - b.x, a.y - b.y);
}

// Six decimals are far finer than anyone can see, and keep the file easy to read.
static inline float tidy(float value)
{
  return (float)(round(value * 1e6) / 1e6);
}

static inline wb_point_t tidy_point(wb_point_t point)
{
  return wb_point(tidy(point.x), tidy(point.y));
}

static inline float distance_between(wb_point_t a, wb_point_t b)
{
  return hypotf(a.x - b.x, a.y - b.y);
}

static inline wb_point_t middle_of_corners(const wb_point_t corners[4])
{
  return wb_point((corners[0].x + corners[1].x + corners[2].x + corners[3].x) / 4,
                  (corners[0].y + corners[1].y + corners[2].y + corners[3].y) / 4);
}

static inline float distance_to_line(wb_point_t point, wb_point_t a, wb_point_t b)
{
  wb_point_t along = minus(b, a), from = minus(point, a);
  float length_squared = along.x * along.x + along.y * along.y;
  float amount = length_squared > 0 ? (from.x * along.x + from.y * along.y) / length_squared : 0;
  amount = fminf(fmaxf(amount, 0), 1);
  return distance_between(point, wb_point(a.x + along.x * amount, a.y + along.y * amount));
}

static inline wb_point_t move_by_bone(const wb_matrix_t* bone, wb_point_t point)
{
  wb_vertex_t moved = wb_vertex_xy(point.x, point.y);
  wb_matrix_transform_vertex(bone, &moved);
  return wb_point(moved.x, moved.y);
}

// The reverse. The bone must not be flat.
static inline wb_point_t unmove_by_bone(const wb_matrix_t* bone, wb_point_t point)
{
  return wb_matrix_untransform_direction(bone, minus(point, move_by_bone(bone, wb_point(0, 0))));
}

// Whether it turns things over, as a mirror does.
static inline bool is_mirrored(const wb_matrix_t* bone)
{
  wb_point_t x = wb_matrix_transform_direction(bone, wb_point(1, 0));
  wb_point_t y = wb_matrix_transform_direction(bone, wb_point(0, 1));
  return x.x * y.y - x.y * y.x < 0;
}

// Corners 0 and 1 are at one end of a piece and 2 and 3 are at the other, so this is the
// order that goes around it.
static const int around[4] = {0, 1, 3, 2};

// A weight for each corner of a triangle. All of them are positive for a point inside it.
static inline bool weigh_in_triangle(wb_point_t point, wb_point_t a, wb_point_t b, wb_point_t c,
                                     float weights[3])
{
  float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
  if (fabsf(area) < 1e-12f) return false;
  weights[1] = ((point.x - a.x) * (c.y - a.y) - (c.x - a.x) * (point.y - a.y)) / area;
  weights[2] = ((b.x - a.x) * (point.y - a.y) - (point.x - a.x) * (b.y - a.y)) / area;
  weights[0] = 1 - weights[1] - weights[2];
  return weights[0] >= 0 && weights[1] >= 0 && weights[2] >= 0;
}

static inline bool is_inside_corners(wb_point_t point, const wb_point_t corners[4])
{
  float weights[3];
  return weigh_in_triangle(point, corners[0], corners[1], corners[3], weights) ||
         weigh_in_triangle(point, corners[0], corners[3], corners[2], weights);
}

#endif
