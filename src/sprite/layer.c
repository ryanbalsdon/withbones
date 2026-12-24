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

#include "layer_internal.h"
#include <limits.h>
#include <withbones/matrix.h>
#include <stdlib.h>
#include <withbones/types.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "json.h"
#include "storage.h"
#include "animation_controller.h"
#include <stdbool.h>

void wb_layer_reset_internal_buffers(wb_layer_t* self);
void wb_layer_internal_render_to_mesh(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t current_matrix);
bool wb_layer_is_independent_follow_mode(wb_layer_t* self);
wb_matrix_t wb_layer_get_transform_matrix(wb_layer_t* self);
wb_vertex_t wb_layer_get_center_vertex(wb_vertex_t* vertices);

WB_DEFINE_ARRAY(child_layers, wb_layer_t*)

struct wb_layer {
  child_layers_t children;
  wb_animation_controller_t* animation_controller;
  wb_frame_t current_frame[WB_KEYFRAME_TYPE_COUNT];

  char* name;
  int render_order;
  bool hidden;

  wb_vertex_t vertices[4];
  wb_follow_mode_t follow_mode[4];

  float current_time;

  wb_matrix_t current_matrix;

  float vertex_buffer[12][3];
  float tex_buffer[12][2];
  float colour_buffer[12][4];
};

static void free_child_layers(wb_layer_t* self) {
  for (int i = 0; i < self->children.count; ++i) wb_layer_free(self->children.items[i]);
  free(self->children.items);
  self->children = (child_layers_t){0};
}

wb_layer_t* wb_layer_alloc(void) {
  wb_layer_t* self = calloc(1, sizeof(*self));
  if (!self) return NULL;
  if (!wb_set_string(&self->name, "Unnamed Layer")) {
    free(self);
    return NULL;
  }
  self->animation_controller = wb_animation_controller_alloc();
  if (!self->animation_controller) {
    free(self->name);
    free(self);
    return NULL;
  }
  self->current_matrix = wb_matrix_identity();
  wb_layer_reset_internal_buffers(self);
  return self;
}

wb_layer_t* wb_layer_reset(wb_layer_t* self) {
  free_child_layers(self);
  wb_animation_controller_reset(self->animation_controller);
  wb_layer_set_name(self, "Unnamed Layer");

  self->current_matrix = wb_matrix_identity();
  self->render_order = 0;
  self->hidden = false;
  self->current_time = 0.0f;

  for (int i = 0; i < 4; i++) {
    self->vertices[i] = wb_vertex_xy(0.0f, 0.0f);
    self->follow_mode[i] = WB_FOLLOW_MODE_INDEPENDENT;
  }

  wb_layer_reset_internal_buffers(self);

  return self;
}
wb_layer_t* wb_layer_free(wb_layer_t* self) {
  free_child_layers(self);
  self->animation_controller = wb_animation_controller_free(self->animation_controller);
  free(self->name);

  free(self);
  return NULL;
}

void wb_layer_set_name(wb_layer_t* self, const char* name) { wb_set_string(&self->name, name); }

void wb_layer_set_vertex(wb_layer_t* self, int vertex_index, float x, float y, wb_follow_mode_t follow_mode) {
  self->vertices[vertex_index] = wb_vertex_xy(x, y);
  self->follow_mode[vertex_index] = follow_mode;
  wb_layer_reset_internal_buffers(self);
}

void wb_layer_reset_internal_buffers(wb_layer_t* self) {
  bool indy_polygon = wb_layer_is_independent_follow_mode(self);

  float untransformed_vertices[5][2];
  float tex_vertices[5][2];
  float colours[5][4];

  for (int i = 0; i < 5; i++) {
    for (int j = 0; j < 4; j++) colours[i][j] = 1.0f;
  }

  for (int i = 0; i < 4; i++) {
    untransformed_vertices[i][0] = self->vertices[i].x;
    untransformed_vertices[i][1] = self->vertices[i].y;

    tex_vertices[i][0] = untransformed_vertices[i][0];
    tex_vertices[i][1] = 1.0f - untransformed_vertices[i][1];
  }

  if (indy_polygon == NO) {
    // untransformed weighting
    float corner_distance_x = untransformed_vertices[0][0] - untransformed_vertices[3][0];
    float corner_distance_y = untransformed_vertices[0][1] - untransformed_vertices[3][1];
    float corner1_distance =
        sqrtf(corner_distance_x * corner_distance_x + corner_distance_y * corner_distance_y);
    corner_distance_x = untransformed_vertices[1][0] - untransformed_vertices[2][0];
    corner_distance_y = untransformed_vertices[1][1] - untransformed_vertices[2][1];
    float corner2_distance =
        sqrt(corner_distance_x * corner_distance_x + corner_distance_y * corner_distance_y);
    float untransformed_corner1_weight = corner2_distance;
    float untransformed_corner2_weight = corner1_distance;
    untransformed_corner1_weight *= 2.0f / (corner1_distance + corner2_distance);
    untransformed_corner2_weight *= 2.0f / (corner1_distance + corner2_distance);

    // 5th-wheel weighted average
    untransformed_vertices[4][0] =
        untransformed_corner1_weight * (untransformed_vertices[0][0] + untransformed_vertices[3][0]) * 0.25f +
        untransformed_corner2_weight * (untransformed_vertices[2][0] + untransformed_vertices[1][0]) * 0.25f;
    untransformed_vertices[4][1] =
        untransformed_corner1_weight * (untransformed_vertices[0][1] + untransformed_vertices[3][1]) * 0.25f +
        untransformed_corner2_weight * (untransformed_vertices[2][1] + untransformed_vertices[1][1]) * 0.25f;
    tex_vertices[4][0] =
        untransformed_corner1_weight * (untransformed_vertices[0][0] + untransformed_vertices[3][0]) * 0.25f +
        untransformed_corner2_weight * (untransformed_vertices[2][0] + untransformed_vertices[1][0]) * 0.25f;
    tex_vertices[4][1] =
        untransformed_corner1_weight * (untransformed_vertices[0][1] + untransformed_vertices[3][1]) * 0.25f +
        untransformed_corner2_weight * (untransformed_vertices[2][1] + untransformed_vertices[1][1]) * 0.25f;
    tex_vertices[4][1] = 1.0f - tex_vertices[4][1];

    colours[4][0] = (colours[0][0] + colours[3][0]) * 0.25f + (colours[2][0] + colours[1][0]) * 0.25f;
    colours[4][1] = (colours[0][1] + colours[3][1]) * 0.25f + (colours[2][1] + colours[1][1]) * 0.25f;
    colours[4][2] = (colours[0][2] + colours[3][2]) * 0.25f + (colours[2][2] + colours[1][2]) * 0.25f;
    colours[4][3] = (colours[0][3] + colours[3][3]) * 0.25f + (colours[2][3] + colours[1][3]) * 0.25f;
  }

  for (int current_index = 0; current_index < ((indy_polygon == NO) ? 12 : 6); current_index++) {
    int current_vertex;
    if (indy_polygon == NO) {
      switch (current_index) {
      case 0:
        current_vertex = 0;
        break;
      case 1:
        current_vertex = 1;
        break;
      case 2:
        current_vertex = 4;
        break;
      case 3:
        current_vertex = 1;
        break;
      case 4:
        current_vertex = 3;
        break;
      case 5:
        current_vertex = 4;
        break;
      case 6:
        current_vertex = 3;
        break;
      case 7:
        current_vertex = 2;
        break;
      case 8:
        current_vertex = 4;
        break;
      case 9:
        current_vertex = 2;
        break;
      case 10:
        current_vertex = 0;
        break;
      case 11:
        current_vertex = 4;
        break;
      }
    } else {
      switch (current_index) {
      case 0:
        current_vertex = 0;
        break;
      case 1:
        current_vertex = 1;
        break;
      case 2:
        current_vertex = 3;
        break;
      case 3:
        current_vertex = 0;
        break;
      case 4:
        current_vertex = 3;
        break;
      case 5:
        current_vertex = 2;
        break;
      }
    }

    self->tex_buffer[current_index][0] = tex_vertices[current_vertex][0];
    self->tex_buffer[current_index][1] = tex_vertices[current_vertex][1];

    self->colour_buffer[current_index][0] = colours[current_vertex][0];
    self->colour_buffer[current_index][1] = colours[current_vertex][1];
    self->colour_buffer[current_index][2] = colours[current_vertex][2];
    self->colour_buffer[current_index][3] = colours[current_vertex][3];

    self->vertex_buffer[current_index][0] = untransformed_vertices[current_vertex][0];
    self->vertex_buffer[current_index][1] = untransformed_vertices[current_vertex][1];
    self->vertex_buffer[current_index][2] = 0.0f;
  }
}

bool wb_layer_is_independent_follow_mode(wb_layer_t* self) {
  return ((WB_FOLLOW_MODE_INDEPENDENT == self->follow_mode[0]) &&
          (WB_FOLLOW_MODE_INDEPENDENT == self->follow_mode[1]) &&
          (WB_FOLLOW_MODE_INDEPENDENT == self->follow_mode[2]) &&
          (WB_FOLLOW_MODE_INDEPENDENT == self->follow_mode[3]));
}
wb_layer_t* wb_layer_new_child(wb_layer_t* self) {
  if (!child_layers_reserve_one(&self->children)) return NULL;
  wb_layer_t* new_child = wb_layer_alloc();
  if (new_child) self->children.items[self->children.count++] = new_child;
  return new_child;
}

wb_layer_t* wb_layer_find_layer_with_name(wb_layer_t* self, const char* search_name) {
  if (search_name == NULL) return NULL;
  if (strcmp(search_name, self->name) == 0) return self;
  for (int i = 0; i < self->children.count; i++) {
    wb_layer_t* returned_layer = wb_layer_find_layer_with_name(self->children.items[i], search_name);
    if (returned_layer != NULL) return returned_layer;
  }
  return NULL;
}

wb_animation_t* wb_layer_new_animation(wb_layer_t* self, const char* animation_name) {
  return wb_animation_controller_new_animation(self->animation_controller, animation_name);
}
wb_animation_t* wb_layer_get_animation(wb_layer_t* self, const char* animation_name) {
  return wb_animation_controller_get_animation(self->animation_controller, animation_name);
}

void wb_layer_add_animation_selection(wb_layer_t* self, const char* animation_name, float start_time) {
  wb_animation_controller_add_selection(self->animation_controller, animation_name, start_time);
  for (int i = 0; i < self->children.count; i++) {
    wb_layer_add_animation_selection(self->children.items[i], animation_name, start_time);
  }
}
void wb_layer_remove_animation_selection(wb_layer_t* self, const char* animation_name) {
  wb_animation_controller_remove_selection(self->animation_controller, animation_name);
  for (int i = 0; i < self->children.count; i++) {
    wb_layer_remove_animation_selection(self->children.items[i], animation_name);
  }
}
void wb_layer_reset_animation_selection(wb_layer_t* self, const char* animation_name) {
  wb_animation_controller_reset_selection(self->animation_controller, animation_name);
  for (int i = 0; i < self->children.count; i++) {
    wb_layer_reset_animation_selection(self->children.items[i], animation_name);
  }
}

void wb_layer_advance_time(wb_layer_t* self, float relative_time) {
  wb_layer_set_time(self, self->current_time + relative_time);
}
void wb_layer_set_time(wb_layer_t* self, float absolute_time) {
  wb_layer_internal_set_time(self, absolute_time, wb_matrix_identity());
}
void wb_layer_internal_set_time(wb_layer_t* self, float absolute_time, wb_matrix_t current_matrix) {
  self->current_time = absolute_time;
  memcpy(&(self->current_matrix), &current_matrix, sizeof(wb_matrix_t));

  wb_animation_controller_update_current_frame(self->animation_controller, self->current_frame,
                                               absolute_time);
  wb_matrix_transform(&(self->current_matrix),
                      wb_vertex_xy(self->current_frame[WB_KEYFRAME_TYPE_TRANSLATION].x,
                                   self->current_frame[WB_KEYFRAME_TYPE_TRANSLATION].y),
                      wb_vertex_xy(self->current_frame[WB_KEYFRAME_TYPE_ROTATION_CENTRE].x,
                                   self->current_frame[WB_KEYFRAME_TYPE_ROTATION_CENTRE].y),
                      wb_vertex_xy(self->current_frame[WB_KEYFRAME_TYPE_SCALE].x,
                                   self->current_frame[WB_KEYFRAME_TYPE_SCALE].y),
                      wb_vertex_z(self->current_frame[WB_KEYFRAME_TYPE_ROTATION].z));

  for (int i = 0; i < self->children.count; i++)
    wb_layer_internal_set_time(self->children.items[i], absolute_time, self->current_matrix);
}

const wb_matrix_t* wb_layer_get_matrix(const wb_layer_t* self) { return &self->current_matrix; }

wb_layer_t* wb_layer_child_at(wb_layer_t* self, int index) {
  if (index < 0 || index >= self->children.count) return NULL;
  return self->children.items[index];
}

wb_mesh_t* wb_layer_render_to_mesh(wb_layer_t* self, wb_mesh_t* mesh) {
  wb_mesh_begin_compiling(mesh);
  int order = INT_MIN;
  for (;;) {
    int next = order;
    wb_layer_render_pass(self, mesh, self->current_matrix, order, &next);
    if (next == order) break;
    order = next;
  }
  wb_mesh_end_compiling(mesh);
  return mesh;
}

void wb_layer_render_pass(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t parent, int order, int* next) {
  if (!self->hidden) {
    if (self->render_order == order)
      wb_layer_internal_render_to_mesh(self, mesh, parent);
    else if (self->render_order > order && (*next == order || self->render_order < *next))
      *next = self->render_order;
  }
  for (int i = 0; i < self->children.count; ++i)
    wb_layer_render_pass(wb_layer_child_at(self, i), mesh, self->current_matrix, order, next);
}

void wb_layer_internal_render_to_mesh(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t current_matrix) {
  bool indy_polygon = wb_layer_is_independent_follow_mode(self);
  wb_vertex_t vertices[5];

  // Step 1: Matrix Setup
  wb_matrix_t matricii[WB_FOLLOW_MODE_COUNT];
  for (int i = 0; i < WB_FOLLOW_MODE_COUNT; i++) matricii[i] = self->current_matrix;
  if (indy_polygon ==
      NO) { // if we're going to need more than the layer's current matrix: calculate all of them
    matricii[WB_FOLLOW_MODE_LINK_PARENT] = current_matrix;
    matricii[WB_FOLLOW_MODE_FOLLOW_PARENT] = current_matrix;
    wb_matrix_blend_matrix(&(self->current_matrix), &current_matrix, 0.5f,
                           &(matricii[WB_FOLLOW_MODE_FOLLOW_PARENT]));

    if (self->children.count > 0) {
      wb_layer_t* child = self->children.items[0];
      wb_matrix_t child_matrix = wb_layer_get_transform_matrix(child);
      matricii[WB_FOLLOW_MODE_LINK_CHILD0] = child_matrix;
      wb_matrix_blend_matrix(&(self->current_matrix), &child_matrix, 0.5f,
                             &(matricii[WB_FOLLOW_MODE_FOLLOW_CHILD0]));
    }
    if (self->children.count > 1) {
      wb_layer_t* child = self->children.items[1];
      wb_matrix_t child_matrix = wb_layer_get_transform_matrix(child);
      matricii[WB_FOLLOW_MODE_LINK_CHILD1] = child_matrix;
      wb_matrix_blend_matrix(&(self->current_matrix), &child_matrix, 0.5f,
                             &(matricii[WB_FOLLOW_MODE_FOLLOW_CHILD1]));
    }
    if (self->children.count > 2) {
      wb_layer_t* child = self->children.items[2];
      wb_matrix_t child_matrix = wb_layer_get_transform_matrix(child);
      matricii[WB_FOLLOW_MODE_LINK_CHILD2] = child_matrix;
      wb_matrix_blend_matrix(&(self->current_matrix), &child_matrix, 0.5f,
                             &(matricii[WB_FOLLOW_MODE_FOLLOW_CHILD2]));
    }
    if (self->children.count > 3) {
      wb_layer_t* child = self->children.items[3];
      wb_matrix_t child_matrix = wb_layer_get_transform_matrix(child);
      matricii[WB_FOLLOW_MODE_LINK_CHILD3] = child_matrix;
      wb_matrix_blend_matrix(&(self->current_matrix), &child_matrix, 0.5f,
                             &(matricii[WB_FOLLOW_MODE_FOLLOW_CHILD3]));
    }
  }

  // Step 2: Vertex Setup
  for (int i = 0; i < 4; i++) {
    int this_follow_mode = self->follow_mode[i];
    wb_matrix_t this_matrix = matricii[this_follow_mode];

    vertices[i] = self->vertices[i];
    wb_matrix_transform_vertex(&this_matrix, &(vertices[i]));
  }

  // Center-Vertex Setup
  if (indy_polygon == NO) { // only if center vertex is required
    vertices[4] = wb_layer_get_center_vertex(vertices);
  }

  if (indy_polygon == NO) {
    for (int current_index = 0; current_index < 12; current_index++) {
      int current_vertex;
      switch (current_index) {
      case 0:
        current_vertex = 0;
        break;
      case 1:
        current_vertex = 1;
        break;
      case 2:
        current_vertex = 4;
        break;
      case 3:
        current_vertex = 1;
        break;
      case 4:
        current_vertex = 3;
        break;
      case 5:
        current_vertex = 4;
        break;
      case 6:
        current_vertex = 3;
        break;
      case 7:
        current_vertex = 2;
        break;
      case 8:
        current_vertex = 4;
        break;
      case 9:
        current_vertex = 2;
        break;
      case 10:
        current_vertex = 0;
        break;
      case 11:
        current_vertex = 4;
        break;
      }

      self->colour_buffer[current_index][0] = 1.0f;
      self->colour_buffer[current_index][1] = 1.0f;
      self->colour_buffer[current_index][2] = 1.0f;
      self->colour_buffer[current_index][3] = 1.0f;

      self->vertex_buffer[current_index][0] = vertices[current_vertex].x;
      self->vertex_buffer[current_index][1] = vertices[current_vertex].y;
      self->vertex_buffer[current_index][2] = vertices[current_vertex].z;
    }
    wb_mesh_add_vertices(mesh, (float*)self->vertex_buffer, (float*)self->tex_buffer,
                         (float*)self->colour_buffer, 12);
  } else {
    for (int current_index = 0; current_index < 6; current_index++) {
      int current_vertex;
      switch (current_index) {
      case 0:
        current_vertex = 0;
        break;
      case 1:
        current_vertex = 1;
        break;
      case 2:
        current_vertex = 3;
        break;
      case 3:
        current_vertex = 0;
        break;
      case 4:
        current_vertex = 3;
        break;
      case 5:
        current_vertex = 2;
        break;
      }

      self->vertex_buffer[current_index][0] = vertices[current_vertex].x;
      self->vertex_buffer[current_index][1] = vertices[current_vertex].y;
      self->vertex_buffer[current_index][2] = vertices[current_vertex].z;

      self->colour_buffer[current_index][0] = 1.0f;
      self->colour_buffer[current_index][1] = 1.0f;
      self->colour_buffer[current_index][2] = 1.0f;
      self->colour_buffer[current_index][3] = 1.0f;
    }

    wb_mesh_add_vertices(mesh, (float*)self->vertex_buffer, (float*)self->tex_buffer,
                         (float*)self->colour_buffer, 6);
  }
}

wb_matrix_t wb_layer_get_transform_matrix(wb_layer_t* self) { return self->current_matrix; }

wb_vertex_t wb_layer_get_center_vertex(wb_vertex_t* vertices) {
  // transformed weighting
  float corner_distance_x = vertices[0].x - vertices[3].x;
  float corner_distance_y = vertices[0].y - vertices[3].y;
  float corner1_distance =
      sqrtf(corner_distance_x * corner_distance_x + corner_distance_y * corner_distance_y);
  corner_distance_x = vertices[1].x - vertices[2].x;
  corner_distance_y = vertices[1].y - vertices[2].y;
  float corner2_distance =
      sqrt(corner_distance_x * corner_distance_x + corner_distance_y * corner_distance_y);
  float corner1weight = corner2_distance;
  float corner2weight = corner1_distance;
  corner1weight *= 2.0f / (corner1_distance + corner2_distance);
  corner2weight *= 2.0f / (corner1_distance + corner2_distance);

  // 5th-wheel weighted average
  wb_vertex_t output;
  output.x = corner1weight * (vertices[0].x + vertices[3].x) * 0.25f +
             corner2weight * (vertices[2].x + vertices[1].x) * 0.25f;
  output.y = corner1weight * (vertices[0].y + vertices[3].y) * 0.25f +
             corner2weight * (vertices[2].y + vertices[1].y) * 0.25f;
  output.z = 0.0f;

  return output;
}

bool wb_layer_to_json(wb_layer_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object) {
  if (!yyjson_mut_obj_add_str(doc, object, "name", self->name) ||
      !yyjson_mut_obj_add_int(doc, object, "render_order", self->render_order))
    return false;
  if (self->hidden && !yyjson_mut_obj_add_int(doc, object, "hidden", 1)) return false;
  yyjson_mut_val* controller = yyjson_mut_obj_add_obj(doc, object, "animation_controller");
  if (!controller || !wb_animation_controller_to_json(self->animation_controller, doc, controller))
    return false;

  yyjson_mut_val* vertices = yyjson_mut_obj_add_arr(doc, object, "vertices");
  for (int i = 0; i < 4; i++) {
    yyjson_mut_val* vertex = yyjson_mut_arr_add_obj(doc, vertices);
    if (!vertex || !yyjson_mut_obj_add_float(doc, vertex, "x", self->vertices[i].x) ||
        !yyjson_mut_obj_add_float(doc, vertex, "y", self->vertices[i].y) ||
        !yyjson_mut_obj_add_int(doc, vertex, "follow_mode", self->follow_mode[i]))
      return false;
  }

  yyjson_mut_val* children = yyjson_mut_obj_add_arr(doc, object, "children");
  for (int i = 0; i < self->children.count; i++) {
    yyjson_mut_val* child = yyjson_mut_arr_add_obj(doc, children);
    if (!child || !wb_layer_to_json(self->children.items[i], doc, child)) return false;
  }

  return children != NULL;
}

wb_layer_t* wb_layer_from_json(wb_layer_t* self, yyjson_val* object) {
  const char* name = yyjson_get_str(yyjson_obj_get(object, "name"));
  yyjson_val* controller = yyjson_obj_get(object, "animation_controller");
  if (!name || !yyjson_is_obj(controller)) return NULL;
  wb_layer_reset(self);
  self->hidden = wb_get_int(object, "hidden") != 0;
  wb_layer_set_name(self, name);
  self->render_order = wb_get_int(object, "render_order");
  if (!wb_animation_controller_from_json(self->animation_controller, controller)) return NULL;

  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "vertices"), i, count, data) {
    if (i >= 4) break;
    self->vertices[i].x = wb_get_float(data, "x");
    self->vertices[i].y = wb_get_float(data, "y");
    int mode = wb_get_int(data, "follow_mode");
    if (mode < 0 || mode >= WB_FOLLOW_MODE_COUNT) return NULL;
    self->follow_mode[i] = mode;
  }

  yyjson_arr_foreach(yyjson_obj_get(object, "children"), i, count, data) {
    wb_layer_t* child = wb_layer_new_child(self);
    if (!child || !wb_layer_from_json(child, data)) return NULL;
  }

  wb_layer_reset_internal_buffers(self);
  return self;
}
