// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// How a layer works
//
// A layer is a bone and a piece of the image that hangs from it. The piece has four
// corners. Its children are layers too, and move with it.
//
// Drawing takes two steps, because a corner can hang from a child's bone. First,
// wb_layer_move_bones finds where every bone is. Then wb_layer_render_pass places the
// corners and adds the triangles to a mesh. sprite.c calls both and explains how
// they fit together.

#include "layer.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "json.h"
#include "storage.h"
#include "animation_controller.h"

WB_DEFINE_ARRAY(child_layers, wb_layer_t*)

struct wb_layer {
  child_layers_t children;
  wb_animation_controller_t* animation_controller;

  char* name;
  int render_order; // lower is drawn first
  bool hidden;      // its children still show

  wb_vertex_t vertices[4]; // the corners, before anything moves them
  wb_follow_mode_t follow_mode[4];

  wb_matrix_t current_matrix; // where the last wb_layer_move_bones put the bone

  // Its two or four triangles, as the mesh takes them.
  wb_vertex_t triangle_positions[12];  // worked out again by every draw
  wb_uv_t triangle_uvs[12];            // only change when the vertices do
  const wb_colour_t* triangle_colours; // always NULL, which means white
};

static void add_to_mesh(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t* parent);
static wb_vertex_t place_corner(wb_layer_t* self, wb_matrix_t* parent, int corner);
static wb_matrix_t* linked_bone(wb_layer_t* self, wb_matrix_t* parent, int link);
static wb_layer_t* child_at(wb_layer_t* self, int index);
static int cut_into_triangles(const wb_layer_t* self, const wb_vertex_t corners[4],
                              wb_vertex_t triangles[12]);
static bool is_stretched(const wb_layer_t* self);
static wb_vertex_t middle_of(const wb_vertex_t corners[4]);
static float distance(wb_vertex_t a, wb_vertex_t b);
static void update_triangle_uvs(wb_layer_t* self);
static void free_child_layers(wb_layer_t* self);
static int min(int a, int b);

// ---- Create and free ----

wb_layer_t* wb_layer_alloc(void)
{
  wb_layer_t* self = calloc(1, sizeof(*self));
  if (self == NULL) return NULL;
  if (!wb_set_string(&self->name, "Unnamed Layer")) return wb_layer_free(self);
  self->animation_controller = wb_animation_controller_alloc();
  if (self->animation_controller == NULL) return wb_layer_free(self);
  self->current_matrix = wb_matrix_identity();
  update_triangle_uvs(self);
  return self;
}

wb_layer_t* wb_layer_free(wb_layer_t* self)
{
  if (self == NULL) return NULL;
  free_child_layers(self);
  wb_animation_controller_free(self->animation_controller);
  free(self->name);
  free(self);
  return NULL;
}

// ---- Move and draw ----

void wb_layer_move_bones(wb_layer_t* self, float time, wb_matrix_t parent)
{
  wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_controller_sample(self->animation_controller, time, movements);
  self->current_matrix = parent;
  wb_matrix_transform(&self->current_matrix, movements[WB_KEYFRAME_TYPE_TRANSLATION],
                      movements[WB_KEYFRAME_TYPE_ROTATION_CENTRE], movements[WB_KEYFRAME_TYPE_SCALE],
                      movements[WB_KEYFRAME_TYPE_ROTATION]);

  for (int i = 0; i < child_layers_count(&self->children); i++)
    wb_layer_move_bones(child_layers_get(&self->children, i), time, self->current_matrix);
}

int wb_layer_render_pass(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t parent, int order)
{
  int next_order = INT_MAX;
  if (!self->hidden)
  {
    if (self->render_order == order)
      add_to_mesh(self, mesh, &parent);
    else if (self->render_order > order)
      next_order = self->render_order;
  }
  for (int i = 0; i < child_layers_count(&self->children); ++i)
  {
    wb_layer_t* child = child_layers_get(&self->children, i);
    next_order = min(next_order, wb_layer_render_pass(child, mesh, self->current_matrix, order));
  }
  return next_order;
}

const wb_matrix_t* wb_layer_get_matrix(const wb_layer_t* self)
{
  return &self->current_matrix;
}

// ---- Select animations, here and in every layer below ----

void wb_layer_reset_animation_selection(wb_layer_t* self, const char* animation_name)
{
  wb_animation_controller_reset_selection(self->animation_controller, animation_name);
  for (int i = 0; i < child_layers_count(&self->children); i++)
  {
    wb_layer_reset_animation_selection(child_layers_get(&self->children, i), animation_name);
  }
}

void wb_layer_add_animation_selection(wb_layer_t* self, const char* animation_name, float start_offset)
{
  wb_animation_controller_add_selection(self->animation_controller, animation_name, start_offset);
  for (int i = 0; i < child_layers_count(&self->children); i++)
  {
    wb_layer_add_animation_selection(child_layers_get(&self->children, i), animation_name, start_offset);
  }
}

// ---- Build ----

void wb_layer_set_name(wb_layer_t* self, const char* name)
{
  wb_set_string(&self->name, name);
}

void wb_layer_set_vertex(wb_layer_t* self, int vertex_index, float x, float y, wb_follow_mode_t follow_mode)
{
  self->vertices[vertex_index] = wb_vertex_xy(x, y);
  self->follow_mode[vertex_index] = follow_mode;
  update_triangle_uvs(self);
}

wb_layer_t* wb_layer_new_child(wb_layer_t* self)
{
  wb_layer_t* new_child = wb_layer_alloc();
  if (new_child == NULL) return NULL;
  if (!child_layers_add(&self->children, new_child)) return wb_layer_free(new_child);
  return new_child;
}

wb_layer_t* wb_layer_find_layer_with_name(wb_layer_t* self, const char* search_name)
{
  if (search_name == NULL) return NULL;
  if (strcmp(search_name, self->name) == 0) return self;
  for (int i = 0; i < child_layers_count(&self->children); i++)
  {
    wb_layer_t* returned_layer =
        wb_layer_find_layer_with_name(child_layers_get(&self->children, i), search_name);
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

float wb_layer_get_animation_length(wb_layer_t* self, const char* animation_name)
{
  wb_animation_t* animation = wb_layer_get_animation(self, animation_name);
  float length = animation != NULL ? wb_animation_get_length(animation) : 0;
  for (int i = 0; i < child_layers_count(&self->children); i++)
  {
    wb_layer_t* child = child_layers_get(&self->children, i);
    length = fmaxf(length, wb_layer_get_animation_length(child, animation_name));
  }
  return length;
}

void wb_layer_set_animation_length(wb_layer_t* self, const char* animation_name, float length)
{
  wb_animation_t* animation = wb_layer_get_animation(self, animation_name);
  if (animation != NULL) wb_animation_set_length(animation, length);
  for (int i = 0; i < child_layers_count(&self->children); i++)
  {
    wb_layer_set_animation_length(child_layers_get(&self->children, i), animation_name, length);
  }
}

// ---- Load and save ----

bool wb_layer_to_json(wb_layer_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  if (!yyjson_mut_obj_add_str(doc, object, "name", self->name) ||
      !yyjson_mut_obj_add_int(doc, object, "render_order", self->render_order))
    return false;
  if (self->hidden && !yyjson_mut_obj_add_int(doc, object, "hidden", 1)) return false;
  yyjson_mut_val* controller = yyjson_mut_obj_add_obj(doc, object, "animation_controller");
  if (controller == NULL) return false;
  if (!wb_animation_controller_to_json(self->animation_controller, doc, controller)) return false;

  yyjson_mut_val* vertices = yyjson_mut_obj_add_arr(doc, object, "vertices");
  for (int i = 0; i < 4; i++)
  {
    yyjson_mut_val* vertex = yyjson_mut_arr_add_obj(doc, vertices);
    if (vertex == NULL) return false;
    if (!yyjson_mut_obj_add_float(doc, vertex, "x", self->vertices[i].x) ||
        !yyjson_mut_obj_add_float(doc, vertex, "y", self->vertices[i].y) ||
        !yyjson_mut_obj_add_int(doc, vertex, "follow_mode", self->follow_mode[i]))
      return false;
  }

  yyjson_mut_val* children = yyjson_mut_obj_add_arr(doc, object, "children");
  for (int i = 0; i < child_layers_count(&self->children); i++)
  {
    yyjson_mut_val* child = yyjson_mut_arr_add_obj(doc, children);
    if (child == NULL) return false;
    if (!wb_layer_to_json(child_layers_get(&self->children, i), doc, child)) return false;
  }

  return children != NULL;
}

wb_layer_t* wb_layer_from_json(wb_layer_t* self, yyjson_val* object)
{
  const char* name = yyjson_get_str(yyjson_obj_get(object, "name"));
  yyjson_val* controller = yyjson_obj_get(object, "animation_controller");
  if (name == NULL) return NULL;
  if (!yyjson_is_obj(controller)) return NULL;
  self->hidden = wb_yyjson_get_int(object, "hidden") != 0;
  wb_layer_set_name(self, name);
  self->render_order = wb_yyjson_get_int(object, "render_order");
  if (wb_animation_controller_from_json(self->animation_controller, controller) == NULL) return NULL;

  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "vertices"), i, count, data)
  {
    if (i >= 4) break;
    self->vertices[i].x = wb_yyjson_get_float(data, "x");
    self->vertices[i].y = wb_yyjson_get_float(data, "y");
    int mode = wb_yyjson_get_int(data, "follow_mode");
    if (mode < 0 || mode >= WB_FOLLOW_MODE_COUNT) return NULL;
    self->follow_mode[i] = mode;
  }

  yyjson_arr_foreach(yyjson_obj_get(object, "children"), i, count, data)
  {
    wb_layer_t* child = wb_layer_new_child(self);
    if (child == NULL) return NULL;
    if (wb_layer_from_json(child, data) == NULL) return NULL;
  }

  update_triangle_uvs(self);
  return self;
}

// ---- Helpers for the shape ----
//
// Corners 0 and 1 are at the bottom of a layer and 2 and 3 are at the top. When
// they all move with one bone, two triangles are enough. When other bones pull on
// some of them, four triangles around a point in the middle, 4, bend smoothly.

static void add_to_mesh(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t* parent)
{
  wb_vertex_t corners[4];
  for (int i = 0; i < 4; i++)
    corners[i] = place_corner(self, parent, i);
  int count = cut_into_triangles(self, corners, self->triangle_positions);
  wb_mesh_add_vertices(mesh, self->triangle_positions, self->triangle_uvs, self->triangle_colours, count);
}

static wb_vertex_t place_corner(wb_layer_t* self, wb_matrix_t* parent, int corner)
{
  // The follow modes are in the same order as the links.
  int mode = self->follow_mode[corner];
  bool follows = mode >= WB_FOLLOW_MODE_FOLLOW_PARENT;
  if (follows) mode += WB_FOLLOW_MODE_LINK_PARENT - WB_FOLLOW_MODE_FOLLOW_PARENT;

  wb_matrix_t bone = *linked_bone(self, parent, mode);
  if (follows) bone = wb_matrix_halfway(&self->current_matrix, &bone);
  wb_vertex_t vertex = self->vertices[corner];
  return *wb_matrix_transform_vertex(&bone, &vertex);
}

// The bone that a corner is linked to. A missing child leaves it on its own bone.
static wb_matrix_t* linked_bone(wb_layer_t* self, wb_matrix_t* parent, int link)
{
  if (link == WB_FOLLOW_MODE_INDEPENDENT) return &self->current_matrix;
  if (link == WB_FOLLOW_MODE_LINK_PARENT) return parent;
  wb_layer_t* child = child_at(self, link - WB_FOLLOW_MODE_LINK_CHILD0);
  return child != NULL ? &child->current_matrix : &self->current_matrix;
}

// Returns NULL if there is no such child.
static wb_layer_t* child_at(wb_layer_t* self, int index)
{
  if (index < 0 || index >= child_layers_count(&self->children)) return NULL;
  return child_layers_get(&self->children, index);
}

// Returns how many corners the triangles have altogether, which is 6 or 12.
static int cut_into_triangles(const wb_layer_t* self, const wb_vertex_t corners[4], wb_vertex_t triangles[12])
{
  static const int square[6] = {0, 1, 3, 0, 3, 2};
  static const int fan[12] = {0, 1, 4, 1, 3, 4, 3, 2, 4, 2, 0, 4};
  if (!is_stretched(self))
  {
    for (int i = 0; i < 6; i++)
      triangles[i] = corners[square[i]];
    return 6;
  }
  wb_vertex_t points[5] = {corners[0], corners[1], corners[2], corners[3], middle_of(corners)};
  for (int i = 0; i < 12; i++)
    triangles[i] = points[fan[i]];
  return 12;
}

static bool is_stretched(const wb_layer_t* self)
{
  for (int i = 0; i < 4; i++)
    if (self->follow_mode[i] != WB_FOLLOW_MODE_INDEPENDENT) return true;
  return false;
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

static float distance(wb_vertex_t a, wb_vertex_t b)
{
  float x = a.x - b.x, y = a.y - b.y;
  return sqrtf(x * x + y * y);
}

// The layer shows the part of the image that it covers before anything moves it.
static void update_triangle_uvs(wb_layer_t* self)
{
  wb_vertex_t triangles[12];
  int count = cut_into_triangles(self, self->vertices, triangles);
  for (int i = 0; i < count; i++)
    self->triangle_uvs[i] = (wb_uv_t){triangles[i].x, 1 - triangles[i].y}; // images start at the top
}

// ---- Other helpers ----

static void free_child_layers(wb_layer_t* self)
{
  for (int i = 0; i < child_layers_count(&self->children); ++i)
    wb_layer_free(child_layers_get(&self->children, i));
  child_layers_free(&self->children);
}

static int min(int a, int b)
{
  return a < b ? a : b;
}
