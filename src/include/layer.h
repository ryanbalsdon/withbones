// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_LAYER_H
#define WB_LAYER_H

// The parts of a layer that only the library uses. The rest is in
// withbones/sprite.h.

#include <withbones/sprite.h>
#include "storage.h"

// Stands for no layer, where a place in the list is expected.
enum { WB_NO_LAYER = -1 };

typedef struct {
  wb_vertex_t position; // before anything moves it
  int follows;          // another layer's place in the list, or WB_NO_LAYER for its own bone
  bool halfway;         // whether it goes between that bone and its own
} wb_corner_t;

// Two or four triangles, with three corners each.
enum { WB_LAYER_MOST_VERTICES = 12 };

// Only layer.c uses what is inside. It is here so that a list can hold whole layers.
struct wb_layer {
  char name[WB_NAME_SIZE];
  int parent; // its place in the list, or WB_NO_LAYER

  int render_order; // lower is drawn first
  bool hidden;      // its children still show

  wb_corner_t corners[4];
  wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT]; // of the bone, from every selected animation
  wb_matrix_t current_matrix;                    // where the last wb_layer_move_bone put the bone

  // Its two or four triangles, as the mesh takes them.
  int triangle_vertex_count;                              // 6 or 12
  wb_vertex_t triangle_positions[WB_LAYER_MOST_VERTICES]; // worked out again by every draw
  wb_uv_t triangle_uvs[WB_LAYER_MOST_VERTICES];           // only change when the vertices do
  const wb_colour_t* triangle_colours;                    // always NULL, which means white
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

// Forgets how the last draw moved the layer.
void wb_layer_clear_movements(wb_layer_t* self);
// Adds one animation's movements, with an entry for each kind.
void wb_layer_add_movements(wb_layer_t* self, const wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT]);
// Moves the layer's bone by its movements. Its parent's bone has to move first. The
// sprite's matrix moves the layers that have no parent.
void wb_layer_move_bone(wb_layer_t* self, const wb_layers_t* layers, const wb_matrix_t* sprite);
// Moves each corner with the bone that it follows.
void wb_layer_place_corners(wb_layer_t* self, const wb_layers_t* layers);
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
// Lower is drawn first.
void wb_layer_set_render_order(wb_layer_t* self, int render_order);
// The children of a hidden layer still show.
void wb_layer_set_hidden(wb_layer_t* self, bool hidden);

const char* wb_layer_get_name(const wb_layer_t* self);
int wb_layer_get_parent(const wb_layer_t* self);
int wb_layer_get_render_order(const wb_layer_t* self);
bool wb_layer_is_hidden(const wb_layer_t* self);
wb_corner_t wb_layer_get_corner(const wb_layer_t* self, int corner);

#endif
