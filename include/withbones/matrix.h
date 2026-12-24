/*
 *    Copyright 2014 Ryan Balsdon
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

#ifndef WB_MATRIX_H
#define WB_MATRIX_H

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

wb_vertex_t wb_vertex(float x, float y, float z);
wb_vertex_t wb_vertex_xy(float x, float y);
wb_vertex_t wb_vertex_z(float z);
wb_matrix_t wb_matrix_identity(void);

wb_vertex_t* wb_matrix_transform_vertex(const wb_matrix_t* matrix, wb_vertex_t* vertex);
wb_matrix_t* wb_matrix_init_with_gl_buffer(wb_matrix_t* matrix);
wb_matrix_t* wb_matrix_blend_matrix(wb_matrix_t* matrix, wb_matrix_t* matrix_to_blend, float ratio,
                                    wb_matrix_t* output);
wb_matrix_t* wb_matrix_transform(wb_matrix_t* matrix, wb_vertex_t translation, wb_vertex_t center,
                                 wb_vertex_t scale, wb_vertex_t rotation);
wb_matrix_t* wb_matrix_init_identity(wb_matrix_t* matrix);

#endif /* WB_MATRIX_H */
