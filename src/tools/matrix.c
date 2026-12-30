// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See LICENSE.

// Matrices that move, turn and stretch points in 2D. Each function stands alone.
//
// The 16 numbers are laid out for OpenGL, but only six matter in 2D:
//
//   x' = x * m11 + y * m21 + m41
//   y' = x * m12 + y * m22 + m42

#include <withbones/matrix.h>
#include <math.h>

static void move_first(wb_matrix_t* matrix, const wb_matrix_t* first);

// ---- Make a matrix ----

wb_matrix_t wb_matrix_identity(void)
{
  return wb_matrix_scale(1);
}

wb_matrix_t wb_matrix_scale(float scale)
{
  return (wb_matrix_t){.m11 = scale, .m22 = scale, .m33 = 1, .m44 = 1};
}

wb_matrix_t wb_matrix_move(wb_point_t distance)
{
  return (wb_matrix_t){.m11 = 1, .m22 = 1, .m33 = 1, .m41 = distance.x, .m42 = distance.y, .m44 = 1};
}

wb_matrix_t wb_matrix_halfway(const wb_matrix_t* a, const wb_matrix_t* b)
{
  wb_matrix_t halfway;
  for (int i = 0; i < 16; i++)
    halfway.data[i] = 0.5f * a->data[i] + 0.5f * b->data[i];
  return halfway;
}

// ---- Use a matrix ----

wb_matrix_t* wb_matrix_transform(wb_matrix_t* matrix, wb_vertex_t translation, wb_vertex_t centre,
                                 wb_vertex_t scale, wb_vertex_t rotation)
{
  const float radians = rotation.z * (float)(M_PI / 180);
  const float s = sinf(radians), c = cosf(radians);

  wb_matrix_t movement = {
      .m11 = scale.x * c, .m12 = scale.x * s, .m21 = -(scale.y * s), .m22 = scale.y * c, .m33 = 1, .m44 = 1};
  // Turning and stretching around the centre leaves the centre where it is.
  movement.m41 = -centre.x * movement.m11 - centre.y * movement.m21 + centre.x + translation.x;
  movement.m42 = -centre.x * movement.m12 - centre.y * movement.m22 + centre.y + translation.y;
  move_first(matrix, &movement);
  return matrix;
}

wb_vertex_t* wb_matrix_transform_vertex(const wb_matrix_t* matrix, wb_vertex_t* vertex)
{
  const float x = vertex->x, y = vertex->y;
  vertex->x = x * matrix->m11 + y * matrix->m21 + matrix->m41;
  vertex->y = x * matrix->m12 + y * matrix->m22 + matrix->m42;
  vertex->z = 0;
  return vertex;
}

wb_point_t wb_matrix_transform_direction(const wb_matrix_t* matrix, wb_point_t direction)
{
  return wb_point(direction.x * matrix->m11 + direction.y * matrix->m21,
                  direction.x * matrix->m12 + direction.y * matrix->m22);
}

wb_point_t wb_matrix_untransform_direction(const wb_matrix_t* matrix, wb_point_t direction)
{
  float area = matrix->m11 * matrix->m22 - matrix->m12 * matrix->m21;
  return wb_point((direction.x * matrix->m22 - direction.y * matrix->m21) / area,
                  (direction.y * matrix->m11 - direction.x * matrix->m12) / area);
}

bool wb_matrix_is_flat(const wb_matrix_t* matrix)
{
  return matrix->m11 * matrix->m22 == matrix->m12 * matrix->m21;
}

float wb_matrix_get_scale(const wb_matrix_t* matrix)
{
  return sqrtf(matrix->m11 * matrix->m11 + matrix->m12 * matrix->m12);
}

// ---- Make a vertex ----

wb_vertex_t wb_vertex_xy(float x, float y)
{
  return (wb_vertex_t){.x = x, .y = y};
}

wb_vertex_t wb_vertex_z(float z)
{
  return (wb_vertex_t){.z = z};
}

// ---- Helpers ----

// Makes the matrix do another movement first, and then its own.
static void move_first(wb_matrix_t* matrix, const wb_matrix_t* first)
{
  const wb_matrix_t then = *matrix;
  matrix->m11 = first->m11 * then.m11 + first->m12 * then.m21;
  matrix->m12 = first->m11 * then.m12 + first->m12 * then.m22;
  matrix->m21 = first->m21 * then.m11 + first->m22 * then.m21;
  matrix->m22 = first->m21 * then.m12 + first->m22 * then.m22;
  matrix->m41 = first->m41 * then.m11 + first->m42 * then.m21 + then.m41;
  matrix->m42 = first->m41 * then.m12 + first->m42 * then.m22 + then.m42;
}
