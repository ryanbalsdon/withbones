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
#include <math.h>
#include <string.h>
#include "json.h"
#include "storage.h"
#include "animation_controller.h"
#include <stdbool.h>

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

  float texture_positions[12][2];
};

// ---- Shape ----
//
// Corners 0 and 1 are at the bottom of a layer and 2 and 3 are at the top. When
// they all move with one bone, two triangles are enough. When other bones pull on
// some of them, four triangles around a point in the middle, 4, bend smoothly.

static const int square[] = {0, 1, 3, 0, 3, 2};
static const int fan[] = {0, 1, 4, 1, 3, 4, 3, 2, 4, 2, 0, 4};

static bool is_stretched(const wb_layer_t* self)
{
  for (int i = 0; i < 4; i++)
    if (self->follow_mode[i] != WB_FOLLOW_MODE_INDEPENDENT) return true;
  return false;
}

static float distance(wb_vertex_t a, wb_vertex_t b)
{
  float x = a.x - b.x, y = a.y - b.y;
  return sqrtf(x * x + y * y);
}

// Between the middles of the two diagonals, and closer to the shorter one's.
static wb_vertex_t middle_of(const wb_vertex_t corners[4])
{
  float rising = distance(corners[0], corners[3]), falling = distance(corners[1], corners[2]);
  float scale = 0.5f / (rising + falling);
  float a = falling * scale, b = rising * scale;
  return wb_vertex_xy(a * (corners[0].x + corners[3].x) + b * (corners[1].x + corners[2].x),
                      a * (corners[0].y + corners[3].y) + b * (corners[1].y + corners[2].y));
}

// The layer shows the part of the image that it covers before anything moves it.
static void update_texture_positions(wb_layer_t* self)
{
  bool stretched = is_stretched(self);
  const int* order = stretched ? fan : square;
  wb_vertex_t points[5];
  memcpy(points, self->vertices, sizeof(self->vertices));
  if (stretched) points[4] = middle_of(points);

  for (int i = 0; i < (stretched ? 12 : 6); i++)
  {
    self->texture_positions[i][0] = points[order[i]].x;
    self->texture_positions[i][1] = 1 - points[order[i]].y; // images start at the top
  }
}

static void free_child_layers(wb_layer_t* self)
{
  for (int i = 0; i < self->children.count; ++i) wb_layer_free(self->children.items[i]);
  free(self->children.items);
  self->children = (child_layers_t){0};
}

wb_layer_t* wb_layer_alloc(void)
{
  wb_layer_t* self = calloc(1, sizeof(*self));
  if (!self) return NULL;
  if (!wb_set_string(&self->name, "Unnamed Layer"))
  {
    free(self);
    return NULL;
  }
  self->animation_controller = wb_animation_controller_alloc();
  if (!self->animation_controller)
  {
    free(self->name);
    free(self);
    return NULL;
  }
  self->current_matrix = wb_matrix_identity();
  update_texture_positions(self);
  return self;
}

wb_layer_t* wb_layer_reset(wb_layer_t* self)
{
  free_child_layers(self);
  wb_animation_controller_reset(self->animation_controller);
  wb_layer_set_name(self, "Unnamed Layer");

  self->current_matrix = wb_matrix_identity();
  self->render_order = 0;
  self->hidden = false;
  self->current_time = 0.0f;

  for (int i = 0; i < 4; i++)
  {
    self->vertices[i] = wb_vertex_xy(0.0f, 0.0f);
    self->follow_mode[i] = WB_FOLLOW_MODE_INDEPENDENT;
  }

  update_texture_positions(self);

  return self;
}
wb_layer_t* wb_layer_free(wb_layer_t* self)
{
  free_child_layers(self);
  self->animation_controller = wb_animation_controller_free(self->animation_controller);
  free(self->name);

  free(self);
  return NULL;
}

void wb_layer_set_name(wb_layer_t* self, const char* name) { wb_set_string(&self->name, name); }

void wb_layer_set_vertex(wb_layer_t* self, int vertex_index, float x, float y, wb_follow_mode_t follow_mode)
{
  self->vertices[vertex_index] = wb_vertex_xy(x, y);
  self->follow_mode[vertex_index] = follow_mode;
  update_texture_positions(self);
}

wb_layer_t* wb_layer_new_child(wb_layer_t* self)
{
  if (!child_layers_reserve_one(&self->children)) return NULL;
  wb_layer_t* new_child = wb_layer_alloc();
  if (new_child) self->children.items[self->children.count++] = new_child;
  return new_child;
}

wb_layer_t* wb_layer_find_layer_with_name(wb_layer_t* self, const char* search_name)
{
  if (search_name == NULL) return NULL;
  if (strcmp(search_name, self->name) == 0) return self;
  for (int i = 0; i < self->children.count; i++)
  {
    wb_layer_t* returned_layer = wb_layer_find_layer_with_name(self->children.items[i], search_name);
    if (returned_layer != NULL) return returned_layer;
  }
  return NULL;
}

wb_animation_t* wb_layer_new_animation(wb_layer_t* self, const char* animation_name)
{
  return wb_animation_controller_new_animation(self->animation_controller, animation_name);
}
wb_animation_t* wb_layer_get_animation(wb_layer_t* self, const char* animation_name)
{
  return wb_animation_controller_get_animation(self->animation_controller, animation_name);
}

void wb_layer_add_animation_selection(wb_layer_t* self, const char* animation_name, float start_time)
{
  wb_animation_controller_add_selection(self->animation_controller, animation_name, start_time);
  for (int i = 0; i < self->children.count; i++)
  {
    wb_layer_add_animation_selection(self->children.items[i], animation_name, start_time);
  }
}
void wb_layer_remove_animation_selection(wb_layer_t* self, const char* animation_name)
{
  wb_animation_controller_remove_selection(self->animation_controller, animation_name);
  for (int i = 0; i < self->children.count; i++)
  {
    wb_layer_remove_animation_selection(self->children.items[i], animation_name);
  }
}
void wb_layer_reset_animation_selection(wb_layer_t* self, const char* animation_name)
{
  wb_animation_controller_reset_selection(self->animation_controller, animation_name);
  for (int i = 0; i < self->children.count; i++)
  {
    wb_layer_reset_animation_selection(self->children.items[i], animation_name);
  }
}

void wb_layer_advance_time(wb_layer_t* self, float relative_time)
{
  wb_layer_set_time(self, self->current_time + relative_time);
}
void wb_layer_set_time(wb_layer_t* self, float absolute_time)
{
  wb_layer_internal_set_time(self, absolute_time, wb_matrix_identity());
}
void wb_layer_internal_set_time(wb_layer_t* self, float absolute_time, wb_matrix_t current_matrix)
{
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

wb_layer_t* wb_layer_child_at(wb_layer_t* self, int index)
{
  if (index < 0 || index >= self->children.count) return NULL;
  return self->children.items[index];
}

// The bone that a corner is linked to. A missing child leaves it on its own bone.
static wb_matrix_t* linked_bone(wb_layer_t* self, wb_matrix_t* parent, int link)
{
  if (link == WB_FOLLOW_MODE_INDEPENDENT) return &self->current_matrix;
  if (link == WB_FOLLOW_MODE_LINK_PARENT) return parent;
  wb_layer_t* child = wb_layer_child_at(self, link - WB_FOLLOW_MODE_LINK_CHILD0);
  return child ? &child->current_matrix : &self->current_matrix;
}

static wb_vertex_t place_corner(wb_layer_t* self, wb_matrix_t* parent, int corner)
{
  // The follow modes are in the same order as the links.
  int mode = self->follow_mode[corner];
  bool follows = mode >= WB_FOLLOW_MODE_FOLLOW_PARENT;
  if (follows) mode += WB_FOLLOW_MODE_LINK_PARENT - WB_FOLLOW_MODE_FOLLOW_PARENT;

  wb_matrix_t* bone = linked_bone(self, parent, mode);
  wb_matrix_t halfway;
  if (follows) bone = wb_matrix_blend_matrix(&self->current_matrix, bone, 0.5f, &halfway);

  wb_vertex_t vertex = self->vertices[corner];
  return *wb_matrix_transform_vertex(bone, &vertex);
}

static void add_to_mesh(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t* parent)
{
  bool stretched = is_stretched(self);
  const int* order = stretched ? fan : square;
  int count = stretched ? 12 : 6;
  wb_vertex_t points[5];
  for (int i = 0; i < 4; i++) points[i] = place_corner(self, parent, i);
  if (stretched) points[4] = middle_of(points);

  wb_vertex_t positions[12];
  float colours[12][4];
  for (int i = 0; i < count; i++)
  {
    positions[i] = points[order[i]];
    for (int j = 0; j < 4; j++) colours[i][j] = 1;
  }
  wb_mesh_add_vertices(mesh, positions[0].data, self->texture_positions[0], colours[0], count);
}

wb_mesh_t* wb_layer_render_to_mesh(wb_layer_t* self, wb_mesh_t* mesh)
{
  wb_mesh_begin_compiling(mesh);
  int order = INT_MIN;
  for (;;)
  {
    int next = order;
    wb_layer_render_pass(self, mesh, self->current_matrix, order, &next);
    if (next == order) break;
    order = next;
  }
  wb_mesh_end_compiling(mesh);
  return mesh;
}

void wb_layer_render_pass(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t parent, int order, int* next)
{
  if (!self->hidden)
  {
    if (self->render_order == order)
      add_to_mesh(self, mesh, &parent);
    else if (self->render_order > order && (*next == order || self->render_order < *next))
      *next = self->render_order;
  }
  for (int i = 0; i < self->children.count; ++i)
    wb_layer_render_pass(wb_layer_child_at(self, i), mesh, self->current_matrix, order, next);
}

bool wb_layer_to_json(wb_layer_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  if (!yyjson_mut_obj_add_str(doc, object, "name", self->name) ||
      !yyjson_mut_obj_add_int(doc, object, "render_order", self->render_order))
    return false;
  if (self->hidden && !yyjson_mut_obj_add_int(doc, object, "hidden", 1)) return false;
  yyjson_mut_val* controller = yyjson_mut_obj_add_obj(doc, object, "animation_controller");
  if (!controller || !wb_animation_controller_to_json(self->animation_controller, doc, controller))
    return false;

  yyjson_mut_val* vertices = yyjson_mut_obj_add_arr(doc, object, "vertices");
  for (int i = 0; i < 4; i++)
  {
    yyjson_mut_val* vertex = yyjson_mut_arr_add_obj(doc, vertices);
    if (!vertex || !yyjson_mut_obj_add_float(doc, vertex, "x", self->vertices[i].x) ||
        !yyjson_mut_obj_add_float(doc, vertex, "y", self->vertices[i].y) ||
        !yyjson_mut_obj_add_int(doc, vertex, "follow_mode", self->follow_mode[i]))
      return false;
  }

  yyjson_mut_val* children = yyjson_mut_obj_add_arr(doc, object, "children");
  for (int i = 0; i < self->children.count; i++)
  {
    yyjson_mut_val* child = yyjson_mut_arr_add_obj(doc, children);
    if (!child || !wb_layer_to_json(self->children.items[i], doc, child)) return false;
  }

  return children != NULL;
}

wb_layer_t* wb_layer_from_json(wb_layer_t* self, yyjson_val* object)
{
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
  yyjson_arr_foreach(yyjson_obj_get(object, "vertices"), i, count, data)
  {
    if (i >= 4) break;
    self->vertices[i].x = wb_get_float(data, "x");
    self->vertices[i].y = wb_get_float(data, "y");
    int mode = wb_get_int(data, "follow_mode");
    if (mode < 0 || mode >= WB_FOLLOW_MODE_COUNT) return NULL;
    self->follow_mode[i] = mode;
  }

  yyjson_arr_foreach(yyjson_obj_get(object, "children"), i, count, data)
  {
    wb_layer_t* child = wb_layer_new_child(self);
    if (!child || !wb_layer_from_json(child, data)) return NULL;
  }

  update_texture_positions(self);
  return self;
}
