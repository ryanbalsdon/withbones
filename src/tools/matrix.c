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
#ifdef __linux__
#include <GL/gl.h>
#else
#include <OpenGL/gl.h>
#endif
#include <math.h>
#include <string.h>
#include <withbones/matrix.h>

wb_matrix_t* wb_matrix_multiply(wb_matrix_t* matrix, wb_matrix_t* matrix_to_multiply);

wb_vertex_t wb_vertex(float x, float y, float z)
{
  wb_vertex_t vertex = {{{x, y, z}}};
  return vertex;
}

wb_vertex_t wb_vertex_xy(float x, float y)
{
  wb_vertex_t vertex = {{{x, y, 0.0f}}};
  return vertex;
}

wb_vertex_t wb_vertex_z(float z)
{
  wb_vertex_t vertex = {{{0.0f, 0.0f, z}}};
  return vertex;
}

wb_vertex_t* wb_matrix_transform_vertex(const wb_matrix_t* matrix, wb_vertex_t* vertex)
{
  wb_vertex_t input;
  memcpy(&input, vertex, sizeof(wb_vertex_t));

  vertex->x = input.x * matrix->data[0] + input.y * matrix->data[4] + matrix->data[12];
  vertex->y = input.x * matrix->data[1] + input.y * matrix->data[5] + matrix->data[13];
  vertex->z = 0.0f;

  return vertex;
}

wb_matrix_t* wb_matrix_init_with_gl_buffer(wb_matrix_t* matrix)
{
  glGetFloatv(GL_MODELVIEW_MATRIX, matrix->data);
  return matrix;
}

wb_matrix_t* wb_matrix_blend_matrix(wb_matrix_t* matrix, wb_matrix_t* matrix_to_blend, float ratio,
                                    wb_matrix_t* output)
{
  int indecies_we_care_about[] = {0, 4, 12, 1, 5, 13};
  for (int i = 0; i < sizeof(indecies_we_care_about) / sizeof(int); i++)
  {
    int index = indecies_we_care_about[i];
    output->data[index] = ratio * matrix->data[index] + (1 - ratio) * matrix_to_blend->data[index];
  }
  return output;
}

wb_matrix_t* wb_matrix_multiply(wb_matrix_t* matrix, wb_matrix_t* matrix_to_multiply)
{
  wb_matrix_t input;
  memcpy(&input, matrix, sizeof(wb_matrix_t));

  matrix->data[0] = matrix_to_multiply->data[0] * input.data[0] + matrix_to_multiply->data[1] * input.data[4];
  matrix->data[1] = matrix_to_multiply->data[0] * input.data[1] + matrix_to_multiply->data[1] * input.data[5];
  matrix->data[4] = matrix_to_multiply->data[4] * input.data[0] + matrix_to_multiply->data[5] * input.data[4];
  matrix->data[5] = matrix_to_multiply->data[4] * input.data[1] + matrix_to_multiply->data[5] * input.data[5];
  matrix->data[12] = matrix_to_multiply->data[12] * input.data[0] +
                     matrix_to_multiply->data[13] * input.data[4] + input.data[12];
  matrix->data[13] = matrix_to_multiply->data[12] * input.data[1] +
                     matrix_to_multiply->data[13] * input.data[5] + input.data[13];

  return matrix;
}

wb_matrix_t* wb_matrix_transform(wb_matrix_t* matrix, wb_vertex_t translation, wb_vertex_t center,
                                 wb_vertex_t scale, wb_vertex_t rotation)
{
  float a = rotation.z * 0.0174532925199432957692369076848861271344287188854172f; // convert degrees to
                                                                                  // radians
  float s = sinf(a);
  float c = cosf(a);
  float scale_x_cos = scale.x * c;
  float scale_x_sin = scale.x * s;
  float scale_y_cos = scale.y * c;
  float scale_y_sin = scale.y * s;

  wb_matrix_t transform;
  memset(&transform, 0, sizeof(wb_matrix_t));

  transform.data[0] = scale_x_cos;
  transform.data[1] = scale_x_sin;
  transform.data[4] = -scale_y_sin;
  transform.data[5] = scale_y_cos;
  transform.data[10] = 1.0f;
  transform.data[12] = -center.x * scale_x_cos + center.y * scale_y_sin + center.x + translation.x;
  transform.data[13] = -center.x * scale_x_sin - center.y * scale_y_cos + center.y + translation.y;
  transform.data[15] = 1.0f;

  return wb_matrix_multiply(matrix, &transform);
}

wb_matrix_t* wb_matrix_init_identity(wb_matrix_t* matrix)
{
  memset(matrix, 0, sizeof(wb_matrix_t));
  matrix->data[0] = 1.0f;
  matrix->data[5] = 1.0f;
  matrix->data[10] = 1.0f;
  matrix->data[15] = 1.0f;

  return matrix;
}

wb_matrix_t wb_matrix_identity(void)
{
  wb_matrix_t matrix;
  wb_matrix_init_identity(&matrix);
  return matrix;
}
