// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_LAYER_H
#define WB_LAYER_H

// The parts of a layer that only the library uses. The rest is in
// withbones/sprite.h.

#include <withbones/sprite.h>
#include "animation_controller.h"
#include "storage.h"

// A sprite keeps all of its layers in one list, with parents before their children. Layers
// know each other by their place in it, so most functions here need the list as well.
WB_DEFINE_ARRAY(wb_layers, wb_layer_t*)

// Stands for no layer, where a place in the list is expected.
enum { WB_NO_LAYER = -1 };

// Returns the place of the layer with this name, or WB_NO_LAYER if there is none.
int wb_layers_find(const wb_layers_t* layers, const char* name);

wb_layer_t* wb_layer_alloc(int parent);
wb_layer_t* wb_layer_free(wb_layer_t* self);

// ---- The steps of a draw. Every layer finishes one before any starts the next ----

// Moves the layer's bone to where it is at this time. Its parent's bone has to move
// first. The sprite's matrix moves the layers that have no parent.
void wb_layer_move_bone(wb_layer_t* self, const wb_layers_t* layers, float time, const wb_matrix_t* sprite);
// Moves each corner with the bone that it follows.
void wb_layer_place_corners(wb_layer_t* self, const wb_layers_t* layers);
// Adds the layer's triangles if it has this render order. Returns its render order if its
// turn is still to come, or INT_MAX if not. That means a layer whose render order is
// INT_MAX is never drawn.
int wb_layer_render_pass(wb_layer_t* self, wb_mesh_t* mesh, int order);

// ---- Build ----

// The other layer is a place in the list, or WB_NO_LAYER for the corner's own bone.
void wb_layer_follow(wb_layer_t* self, int corner, int other, bool halfway);
// Returns false and keeps the old name if the new one is missing or too long.
bool wb_layer_set_name(wb_layer_t* self, const char* name);
const char* wb_layer_get_name(const wb_layer_t* self);
int wb_layer_get_parent(const wb_layer_t* self);

wb_animation_controller_t* wb_layer_get_controller(wb_layer_t* self);

#endif
