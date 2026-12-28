// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// How a layer works
//
// A layer is a bone and a piece of the image that hangs from it. The piece has four
// corners. A layer can have a parent, and moves with it.
//
// Animations say how a layer moves, and it adds up what they say. From there, drawing
// takes three steps. wb_layer_move_bone finds where the bone is. Then wb_layer_place_corners stretches the
// piece, once every bone has moved, because a corner can follow any other layer's. Last, wb_layer_render_pass
// adds the triangles to a mesh. sprite.c keeps the list of layers and starts each step.

#include "layer.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "json.h"

typedef struct {
  wb_vertex_t position; // before anything moves it
  int follows;          // another layer's place in the list, or WB_NO_LAYER for its own bone
  bool halfway;         // whether it goes between that bone and its own
} layer_corner_t;

struct wb_layer {
  char name[WB_NAME_SIZE];
  int parent; // its place in the list, or WB_NO_LAYER

  int render_order; // lower is drawn first
  bool hidden;      // its children still show

  layer_corner_t corners[4];
  wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT]; // of the bone, from every selected animation
  wb_matrix_t current_matrix;                    // where the last wb_layer_move_bone put the bone

  // Its two or four triangles, as the mesh takes them.
  int triangle_vertex_count;           // 6 or 12
  wb_vertex_t triangle_positions[12];  // worked out again by every draw
  wb_uv_t triangle_uvs[12];            // only change when the vertices do
  const wb_colour_t* triangle_colours; // always NULL, which means white
};

static wb_vertex_t combine(wb_keyframe_type_t type, wb_vertex_t a, wb_vertex_t b);
static wb_matrix_t bone_for(const wb_layer_t* self, const wb_layers_t* layers, const layer_corner_t* corner);
static int cut_into_triangles(const wb_layer_t* self, const wb_vertex_t corners[4],
                              wb_vertex_t triangles[12]);
static bool is_stretched(const wb_layer_t* self);
static wb_vertex_t middle_of(const wb_vertex_t corners[4]);
static float distance(wb_vertex_t a, wb_vertex_t b);
static void update_triangle_uvs(wb_layer_t* self);

// ---- Create and free ----

wb_layer_t* wb_layer_alloc(int parent)
{
  wb_layer_t* self = calloc(1, sizeof(*self));
  if (self == NULL) return NULL;
  wb_layer_set_name(self, "Unnamed Layer");
  self->parent = parent;
  for (int i = 0; i < 4; i++)
    self->corners[i].follows = WB_NO_LAYER;
  self->current_matrix = wb_matrix_identity();
  update_triangle_uvs(self);
  return self;
}

wb_layer_t* wb_layer_free(wb_layer_t* self)
{
  free(self);
  return NULL;
}

// ---- Move and draw ----

void wb_layer_clear_movements(wb_layer_t* self)
{
  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
    self->movements[type] = wb_layer_no_movement(type);
}

void wb_layer_add_movements(wb_layer_t* self, const wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT])
{
  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
    self->movements[type] = combine(type, self->movements[type], movements[type]);
}

wb_vertex_t wb_layer_no_movement(wb_keyframe_type_t type)
{
  if (type == WB_KEYFRAME_TYPE_SCALE) return (wb_vertex_t){.x = 1, .y = 1, .z = 1};
  return (wb_vertex_t){.x = 0, .y = 0, .z = 0};
}

void wb_layer_move_bone(wb_layer_t* self, const wb_layers_t* layers, const wb_matrix_t* sprite)
{
  const wb_vertex_t* movements = self->movements;
  self->current_matrix = *sprite;
  if (self->parent != WB_NO_LAYER) self->current_matrix = wb_layers_get(layers, self->parent)->current_matrix;
  wb_matrix_transform(&self->current_matrix, movements[WB_KEYFRAME_TYPE_TRANSLATION],
                      movements[WB_KEYFRAME_TYPE_ROTATION_CENTRE], movements[WB_KEYFRAME_TYPE_SCALE],
                      movements[WB_KEYFRAME_TYPE_ROTATION]);
}

void wb_layer_place_corners(wb_layer_t* self, const wb_layers_t* layers)
{
  if (self->hidden) return;
  wb_vertex_t placed[4];
  for (int i = 0; i < 4; i++)
  {
    const wb_matrix_t bone = bone_for(self, layers, &self->corners[i]);
    placed[i] = self->corners[i].position;
    wb_matrix_transform_vertex(&bone, &placed[i]);
  }
  self->triangle_vertex_count = cut_into_triangles(self, placed, self->triangle_positions);
}

int wb_layer_render_pass(wb_layer_t* self, wb_mesh_t* mesh, int order)
{
  if (self->hidden) return INT_MAX;
  if (self->render_order > order) return self->render_order;
  if (self->render_order == order)
    wb_mesh_add_vertices(mesh, self->triangle_positions, self->triangle_uvs, self->triangle_colours,
                         self->triangle_vertex_count);
  return INT_MAX;
}

const wb_matrix_t* wb_layer_get_matrix(const wb_layer_t* self)
{
  return &self->current_matrix;
}

// ---- Build ----

bool wb_layer_set_name(wb_layer_t* self, const char* name)
{
  return wb_copy_name(self->name, name);
}

void wb_layer_set_vertex(wb_layer_t* self, int corner, float x, float y)
{
  self->corners[corner].position = wb_vertex_xy(x, y);
  update_triangle_uvs(self);
}

void wb_layer_follow(wb_layer_t* self, int corner, int other, bool halfway)
{
  self->corners[corner].follows = other;
  self->corners[corner].halfway = halfway;
  update_triangle_uvs(self);
}

const char* wb_layer_get_name(const wb_layer_t* self)
{
  return self->name;
}

int wb_layer_get_parent(const wb_layer_t* self)
{
  return self->parent;
}

// ---- Find ----

int wb_layers_find(const wb_layers_t* layers, const char* name)
{
  if (name == NULL) return WB_NO_LAYER;
  for (int i = 0; i < wb_layers_count(layers); i++)
  {
    if (strcmp(wb_layers_get(layers, i)->name, name) == 0) return i;
  }
  return WB_NO_LAYER;
}

// ---- Load and save ----

bool wb_layer_to_json(wb_layer_t* self, const wb_layers_t* layers, yyjson_mut_doc* doc,
                      yyjson_mut_val* object)
{
  if (!yyjson_mut_obj_add_str(doc, object, "name", self->name) ||
      !yyjson_mut_obj_add_int(doc, object, "render_order", self->render_order))
    return false;
  if (self->hidden && !yyjson_mut_obj_add_int(doc, object, "hidden", 1)) return false;

  yyjson_mut_val* vertices = yyjson_mut_obj_add_arr(doc, object, "vertices");
  for (int i = 0; i < 4; i++)
  {
    const layer_corner_t* corner = &self->corners[i];
    yyjson_mut_val* vertex = yyjson_mut_arr_add_obj(doc, vertices);
    if (vertex == NULL) return false;
    if (!yyjson_mut_obj_add_float(doc, vertex, "x", corner->position.x) ||
        !yyjson_mut_obj_add_float(doc, vertex, "y", corner->position.y))
      return false;
    if (corner->follows == WB_NO_LAYER) continue;
    const char* name = wb_layers_get(layers, corner->follows)->name;
    if (!yyjson_mut_obj_add_str(doc, vertex, "follows", name)) return false;
    if (corner->halfway && !yyjson_mut_obj_add_int(doc, vertex, "halfway", 1)) return false;
  }

  return true;
}

wb_layer_t* wb_layer_from_json(wb_layer_t* self, yyjson_val* object)
{
  const char* name = yyjson_get_str(yyjson_obj_get(object, "name"));
  // Every file in the old format has these. Ignoring them would lose its animations.
  if (yyjson_obj_get(object, "animation_controller") != NULL) return NULL;
  self->hidden = wb_yyjson_get_int(object, "hidden") != 0;
  if (!wb_layer_set_name(self, name)) return NULL;
  self->render_order = wb_yyjson_get_int(object, "render_order");

  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "vertices"), i, count, data)
  {
    if (i >= 4) break;
    self->corners[i].position.x = wb_yyjson_get_float(data, "x");
    self->corners[i].position.y = wb_yyjson_get_float(data, "y");
  }

  update_triangle_uvs(self);
  return self;
}

bool wb_layer_follows_from_json(wb_layer_t* self, const wb_layers_t* layers, yyjson_val* object)
{
  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "vertices"), i, count, data)
  {
    if (i >= 4) break;
    yyjson_val* name = yyjson_obj_get(data, "follows");
    if (name == NULL) continue;
    int other = wb_layers_find(layers, yyjson_get_str(name));
    if (other == WB_NO_LAYER) return false;
    wb_layer_follow(self, i, other, wb_yyjson_get_int(data, "halfway") != 0);
  }
  return true;
}

// ---- Helpers for moving ----

// Movements add up and scales multiply.
static wb_vertex_t combine(wb_keyframe_type_t type, wb_vertex_t a, wb_vertex_t b)
{
  if (type == WB_KEYFRAME_TYPE_SCALE) return (wb_vertex_t){.x = a.x * b.x, .y = a.y * b.y, .z = a.z * b.z};
  return (wb_vertex_t){.x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z};
}

// ---- Helpers for the shape ----
//
// Corners 0 and 1 are at the bottom of a layer and 2 and 3 are at the top. When
// they all move with one bone, two triangles are enough. When some of them
// follow other bones, four triangles around a point in the middle, 4, bend smoothly.

static wb_matrix_t bone_for(const wb_layer_t* self, const wb_layers_t* layers, const layer_corner_t* corner)
{
  if (corner->follows == WB_NO_LAYER) return self->current_matrix;
  const wb_matrix_t* other = &wb_layers_get(layers, corner->follows)->current_matrix;
  if (corner->halfway) return wb_matrix_halfway(&self->current_matrix, other);
  return *other;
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
    if (self->corners[i].follows != WB_NO_LAYER) return true;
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
  wb_vertex_t corners[4], triangles[12];
  for (int i = 0; i < 4; i++)
    corners[i] = self->corners[i].position;
  int count = cut_into_triangles(self, corners, triangles);
  for (int i = 0; i < count; i++)
    self->triangle_uvs[i] = (wb_uv_t){triangles[i].x, 1 - triangles[i].y}; // images start at the top
}
