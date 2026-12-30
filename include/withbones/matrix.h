// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See LICENSE.

#ifndef WB_MATRIX_H
#define WB_MATRIX_H

// Matrices place things in 2D. One can move, turn and stretch a point, all at once.
// Make one with the first group of functions, add movements to it with
// wb_matrix_transform, and move points with wb_matrix_transform_vertex. The numbers are
// laid out for OpenGL. Nothing outside matrix.c needs to know what each one does.

#include <withbones/types.h>

typedef struct {
  union {
    float data[16];
    struct {
      float m11, m12, m13, m14;
      float m21, m22, m23, m24;
      float m31, m32, m33, m34;
      float m41, m42, m43, m44;
    };
  };
} wb_matrix_t;

typedef struct {
  union {
    float data[3];
    struct {
      float x, y, z;
    };
  };
} wb_vertex_t;

wb_vertex_t wb_vertex_xy(float x, float y);
wb_vertex_t wb_vertex_z(float z);

// ---- Make a matrix ----

// Changes nothing.
wb_matrix_t wb_matrix_identity(void);
// Makes everything this many times larger, in both directions.
wb_matrix_t wb_matrix_scale(float scale);
// Moves everything by this much.
wb_matrix_t wb_matrix_move(wb_point_t distance);
// Puts every point halfway between where the two would put it.
wb_matrix_t wb_matrix_halfway(const wb_matrix_t* a, const wb_matrix_t* b);

// ---- Use a matrix ----

// Adds a movement inside the matrix's own space. It scales, then rotates around the
// centre, then translates. Rotation is the z, in degrees counterclockwise.
wb_matrix_t* wb_matrix_transform(wb_matrix_t* matrix, wb_vertex_t translation, wb_vertex_t centre,
                                 wb_vertex_t scale, wb_vertex_t rotation);
wb_vertex_t* wb_matrix_transform_vertex(const wb_matrix_t* matrix, wb_vertex_t* vertex);

// A direction, such as a velocity, is turned and stretched but not moved.
wb_point_t wb_matrix_transform_direction(const wb_matrix_t* matrix, wb_point_t direction);
// The reverse. The matrix must not be flat.
wb_point_t wb_matrix_untransform_direction(const wb_matrix_t* matrix, wb_point_t direction);
// Whether it squashes everything onto a line or a point, which cannot be reversed.
bool wb_matrix_is_flat(const wb_matrix_t* matrix);
// How many times longer it makes a horizontal line.
float wb_matrix_get_scale(const wb_matrix_t* matrix);

#endif
