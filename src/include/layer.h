// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_LAYER_H
#define WB_LAYER_H

// The parts of a layer that only the library uses. The rest is in
// withbones/sprite.h and withbones/edit.h.

#include <withbones/edit.h>
#include "storage.h"

// Two or four triangles, with three corners each.
enum { WB_LAYER_MOST_VERTICES = 12 };

// Only layer.c uses what is inside. It is here so that a list can hold whole layers.
struct wb_layer {
  char name[WB_NAME_SIZE];
  int parent; // its place in the list, or WB_NO_LAYER

  int render_order; // lower is drawn first
  bool hidden;      // its children still show

  bool has_picture; // whether anything has set the corners. Without them it only moves its children
  wb_corner_t corners[4];
  wb_layout_t layout;
  float alpha;                                   // or WB_NO_ALPHA
  wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT]; // of the bone, from its layout and every selected animation
  wb_matrix_t current_matrix;                    // where the last wb_layer_move_bone put the bone

  // Its two or four triangles, as the mesh takes them.
  int triangle_vertex_count;                              // 6 or 12
  wb_vertex_t triangle_positions[WB_LAYER_MOST_VERTICES]; // worked out again by every draw
  wb_uv_t triangle_uvs[WB_LAYER_MOST_VERTICES];           // only change when the corners do
};

// A sprite keeps all of its layers in one list, with parents before their children. Layers
// know each other by their place in it, so most functions here need the list as well. Only
// the sprite adds to it.
WB_DEFINE_ARRAY(wb_layers, wb_layer_t)

// Returns the place of the layer with this name, or WB_NO_LAYER if there is none.
int wb_layers_find(const wb_layers_t* layers, const char* name);

// The parent is a place in the list, or WB_NO_LAYER.
wb_layer_t wb_layer_make(int parent);

// ---- The steps of a draw. Every layer finishes one before any starts the next ----

// Forgets how the last draw moved the layer, and starts again from its layout.
void wb_layer_start_movements(wb_layer_t* self);
// Adds one animation's movements, with an entry for each kind.
void wb_layer_add_movements(wb_layer_t* self, const wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT]);
// Moves the layer's bone by its movements, and gives it its parent's alpha if it has none. The
// parent's bone has to move first. The sprite's matrix moves the layers that have no parent.
void wb_layer_move_bone(wb_layer_t* self, const wb_layers_t* layers, const wb_matrix_t* sprite);
// Moves each corner with the bone that it follows.
void wb_layer_place_corners(wb_layer_t* self, const wb_layers_t* layers);
// Where wb_layer_place_corners puts them.
void wb_layer_get_placed_corners(const wb_layer_t* self, const wb_layers_t* layers, wb_vertex_t placed[4]);
// Adds the layer's triangles if it has this render order. Returns its render order if its
// turn is still to come, or INT_MAX if not. That means a layer whose render order is
// INT_MAX is never drawn.
int wb_layer_render_pass(wb_layer_t* self, wb_mesh_t* mesh, int order);

// The entry for a kind of movement that changes nothing.
wb_vertex_t wb_layer_no_movement(wb_keyframe_type_t type);

// ---- Build ----

// The other layer is a place in the list, or WB_NO_LAYER for the corner's own bone.
void wb_layer_follow(wb_layer_t* self, int corner, int other, bool halfway);
// Returns false and keeps the old name if the new one is missing or too long.
bool wb_layer_set_name(wb_layer_t* self, const char* name);
void wb_layer_set_parent(wb_layer_t* self, int parent);
// Swaps every place the layer knows for a new one, which is in the array at the old place.
void wb_layer_correct_places(wb_layer_t* self, const int* new_places);

#endif
