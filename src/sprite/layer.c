// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// How a layer works
//
// A layer is a bone and a piece of the image that hangs from it. The piece has four
// corners. Each has a place in the image and another in the layer's shape. A layer can have a
// parent, and moves with it.
//
// Its layout says where it goes when nothing is playing. Animations move it from there, and
// it adds up what they say. Alpha is the exception: an animation's replaces the layer's own,
// and a layer that has none takes its parent's. A layer's z, which says what is in front, is added to its
// parent's. From there, drawing takes three steps. wb_layer_move_bone
// finds where the bone is. Then wb_layer_place_corners stretches the piece, once every bone has moved,
// because a corner can follow any other layer's. Last, wb_layer_add_to_mesh adds the triangles to a mesh.
// sprite.c keeps the list of layers and starts each step.

#include "layer.h"
#include <math.h>
#include <string.h>

// A layer's z is a whole number, but easing goes through fractions of it. Floats cannot add those up exactly,
// and layers that should be level would keep swapping places. So z is counted in thousandths while it is
// added up, because whole numbers do add up exactly.
static const float z_steps = 1000;

static wb_vertex_t combine(wb_keyframe_type_t type, wb_vertex_t a, wb_vertex_t b);
static wb_matrix_t bone_for(const wb_layer_t* self, const wb_layers_t* layers, const wb_corner_t* corner);
static int cut_into_triangles(const wb_layer_t* self, const wb_vertex_t corners[4],
                              const wb_vertex_t shape[4], wb_vertex_t triangles[12]);
static bool is_stretched(const wb_layer_t* self);
static wb_vertex_t middle_of(const wb_vertex_t corners[4], const wb_vertex_t shape[4]);
static float distance(wb_vertex_t a, wb_vertex_t b);
static void update_triangle_uvs(wb_layer_t* self);

// ---- Create ----

wb_layer_t wb_layer_make(int parent)
{
  wb_layer_t layer = {.name = "Unnamed Layer",
                      .parent = parent,
                      .alpha = WB_NO_ALPHA,
                      .current_matrix = wb_matrix_identity()};
  for (int i = 0; i < 4; i++)
    layer.corners[i].follows = WB_NO_LAYER;
  wb_layer_start_movements(&layer);
  update_triangle_uvs(&layer);
  return layer;
}

// ---- Move and draw ----

void wb_layer_start_movements(wb_layer_t* self)
{
  const wb_layout_t* layout = &self->layout;
  self->movements[WB_KEYFRAME_TYPE_TRANSLATION] = wb_vertex_xy(layout->position.x, layout->position.y);
  self->movements[WB_KEYFRAME_TYPE_ROTATION] = wb_vertex_z(layout->rotation);
  self->movements[WB_KEYFRAME_TYPE_PIVOT] = wb_vertex_xy(layout->pivot.x, layout->pivot.y);
  self->movements[WB_KEYFRAME_TYPE_SCALE] = wb_layer_no_movement(WB_KEYFRAME_TYPE_SCALE);
  self->movements[WB_KEYFRAME_TYPE_ALPHA] = (wb_vertex_t){.x = self->alpha};
  self->movements[WB_KEYFRAME_TYPE_Z] = wb_vertex_z(self->z * z_steps);
}

void wb_layer_add_movement(wb_layer_t* self, wb_keyframe_type_t type, wb_vertex_t movement)
{
  self->movements[type] = combine(type, self->movements[type], movement);
}

wb_vertex_t wb_layer_no_movement(wb_keyframe_type_t type)
{
  if (type == WB_KEYFRAME_TYPE_SCALE) return (wb_vertex_t){.x = 1, .y = 1, .z = 1};
  if (type == WB_KEYFRAME_TYPE_ALPHA) return (wb_vertex_t){.x = WB_NO_ALPHA};
  return (wb_vertex_t){.x = 0, .y = 0, .z = 0};
}

void wb_layer_move_bone(wb_layer_t* self, const wb_layers_t* layers, const wb_matrix_t* sprite)
{
  wb_vertex_t* movements = self->movements;
  self->current_matrix = *sprite;
  float parent_alpha = 1, parent_z = 0;
  if (self->parent != WB_NO_LAYER)
  {
    const wb_layer_t* parent = wb_layers_at(layers, self->parent);
    self->current_matrix = parent->current_matrix;
    parent_alpha = parent->movements[WB_KEYFRAME_TYPE_ALPHA].x;
    parent_z = parent->movements[WB_KEYFRAME_TYPE_Z].z;
  }
  if (movements[WB_KEYFRAME_TYPE_ALPHA].x < 0) movements[WB_KEYFRAME_TYPE_ALPHA].x = parent_alpha;
  movements[WB_KEYFRAME_TYPE_Z].z += parent_z;
  wb_matrix_transform(&self->current_matrix, movements[WB_KEYFRAME_TYPE_TRANSLATION],
                      movements[WB_KEYFRAME_TYPE_PIVOT], movements[WB_KEYFRAME_TYPE_SCALE],
                      movements[WB_KEYFRAME_TYPE_ROTATION]);
}

void wb_layer_place_corners(wb_layer_t* self, const wb_layers_t* layers)
{
  if (self->hidden || !self->has_picture) return;
  wb_vertex_t placed[4];
  wb_layer_get_placed_corners(self, layers, placed);
  self->triangle_vertex_count = cut_into_triangles(self, placed, placed, self->triangle_positions);
}

void wb_layer_get_placed_corners(const wb_layer_t* self, const wb_layers_t* layers, wb_vertex_t placed[4])
{
  for (int i = 0; i < 4; i++)
  {
    const wb_matrix_t bone = bone_for(self, layers, &self->corners[i]);
    placed[i] = self->corners[i].position;
    wb_matrix_transform_vertex(&bone, &placed[i]);
  }
}

void wb_layer_add_to_mesh(const wb_layer_t* self, wb_mesh_t* mesh)
{
  if (self->hidden || !self->has_picture) return;
  float alpha = self->movements[WB_KEYFRAME_TYPE_ALPHA].x;
  if (alpha == 0) return;
  wb_colour_t colours[WB_LAYER_MOST_VERTICES];
  for (int i = 0; i < self->triangle_vertex_count && alpha < 1; i++)
    colours[i] = (wb_colour_t){1, 1, 1, alpha};
  wb_mesh_add_vertices(mesh, self->triangle_positions, self->triangle_uvs, alpha < 1 ? colours : NULL,
                       self->triangle_vertex_count);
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
  wb_layer_set_uv(self, corner, x, y);
}

void wb_layer_set_uv(wb_layer_t* self, int corner, float u, float v)
{
  self->has_picture = true;
  self->corners[corner].uv = (wb_uv_t){u, v};
  update_triangle_uvs(self);
}

void wb_layer_set_layout(wb_layer_t* self, wb_layout_t layout)
{
  self->layout = layout;
}

void wb_layer_set_alpha(wb_layer_t* self, float alpha)
{
  self->alpha = alpha;
}

void wb_layer_follow(wb_layer_t* self, int corner, int other, bool halfway)
{
  self->corners[corner].follows = other;
  self->corners[corner].halfway = halfway;
  update_triangle_uvs(self);
}

void wb_layer_set_z(wb_layer_t* self, int z)
{
  self->z = z;
}

void wb_layer_set_hidden(wb_layer_t* self, bool hidden)
{
  self->hidden = hidden;
}

void wb_layer_set_parent(wb_layer_t* self, int parent)
{
  self->parent = parent;
}

void wb_layer_correct_places(wb_layer_t* self, const int* new_places)
{
  if (self->parent != WB_NO_LAYER) self->parent = new_places[self->parent];
  for (int i = 0; i < 4; i++)
  {
    wb_corner_t* corner = &self->corners[i];
    if (corner->follows != WB_NO_LAYER) corner->follows = new_places[corner->follows];
    if (corner->follows == WB_NO_LAYER) corner->halfway = false;
  }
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

int wb_layer_get_z(const wb_layer_t* self)
{
  return self->z;
}

bool wb_layer_is_hidden(const wb_layer_t* self)
{
  return self->hidden;
}

float wb_layer_get_alpha(const wb_layer_t* self)
{
  return self->alpha;
}

bool wb_layer_has_picture(const wb_layer_t* self)
{
  return self->has_picture;
}

wb_vertex_t wb_layer_get_movement(const wb_layer_t* self, wb_keyframe_type_t type)
{
  if (type == WB_KEYFRAME_TYPE_Z) return wb_vertex_z(self->movements[type].z / z_steps);
  return self->movements[type];
}

wb_layout_t wb_layer_get_layout(const wb_layer_t* self)
{
  return self->layout;
}

wb_corner_t wb_layer_get_corner(const wb_layer_t* self, int corner)
{
  return self->corners[corner];
}

// ---- Find ----

int wb_layers_find(const wb_layers_t* layers, const char* name)
{
  if (name == NULL) return WB_NO_LAYER;
  for (int i = 0; i < wb_layers_count(layers); i++)
  {
    if (strcmp(wb_layers_at(layers, i)->name, name) == 0) return i;
  }
  return WB_NO_LAYER;
}

// ---- Helpers for moving ----

// Movements add up, scales multiply, and the later alpha replaces the earlier one.
static wb_vertex_t combine(wb_keyframe_type_t type, wb_vertex_t a, wb_vertex_t b)
{
  if (type == WB_KEYFRAME_TYPE_SCALE) return (wb_vertex_t){.x = a.x * b.x, .y = a.y * b.y, .z = a.z * b.z};
  if (type == WB_KEYFRAME_TYPE_ALPHA) return b.x < 0 ? a : b;
  if (type == WB_KEYFRAME_TYPE_Z) return wb_vertex_z(a.z + roundf(b.z * z_steps));
  return (wb_vertex_t){.x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z};
}

// ---- Helpers for the shape ----
//
// Corners 0 and 1 are at the bottom of a layer and 2 and 3 are at the top. When
// they all move with one bone, two triangles are enough. When some of them
// follow other bones, four triangles around a point in the middle, 4, bend smoothly.

static wb_matrix_t bone_for(const wb_layer_t* self, const wb_layers_t* layers, const wb_corner_t* corner)
{
  if (corner->follows == WB_NO_LAYER) return self->current_matrix;
  const wb_matrix_t* other = &wb_layers_at(layers, corner->follows)->current_matrix;
  if (corner->halfway) return wb_matrix_halfway(&self->current_matrix, other);
  return *other;
}

// The shape decides where the middle goes. Returns how many corners the triangles have
// altogether, which is 6 or 12.
static int cut_into_triangles(const wb_layer_t* self, const wb_vertex_t corners[4],
                              const wb_vertex_t shape[4], wb_vertex_t triangles[12])
{
  static const int square[6] = {0, 1, 3, 0, 3, 2};
  static const int fan[12] = {0, 1, 4, 1, 3, 4, 3, 2, 4, 2, 0, 4};
  if (!is_stretched(self))
  {
    for (int i = 0; i < 6; i++)
      triangles[i] = corners[square[i]];
    return 6;
  }
  wb_vertex_t points[5] = {corners[0], corners[1], corners[2], corners[3], middle_of(corners, shape)};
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

// Between the middles of the two diagonals, and closer to the one that is shorter in the shape.
static wb_vertex_t middle_of(const wb_vertex_t corners[4], const wb_vertex_t shape[4])
{
  float rising = distance(shape[0], shape[3]), falling = distance(shape[1], shape[2]);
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

// Cuts the piece of the image into the same triangles as the shape.
static void update_triangle_uvs(wb_layer_t* self)
{
  wb_vertex_t corners[4], shape[4], triangles[12];
  for (int i = 0; i < 4; i++)
  {
    corners[i] = wb_vertex_xy(self->corners[i].uv.u, self->corners[i].uv.v);
    shape[i] = self->corners[i].position;
  }
  int count = cut_into_triangles(self, corners, shape, triangles);
  for (int i = 0; i < count; i++)
    self->triangle_uvs[i] = (wb_uv_t){triangles[i].x, 1 - triangles[i].y}; // a mesh starts at the top
}
