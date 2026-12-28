// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_LAYER_H
#define WB_LAYER_H

// The parts of a layer that only the library uses. The rest is in
// withbones/sprite.h.

#include <withbones/sprite.h>

wb_layer_t* wb_layer_alloc(void);
wb_layer_t* wb_layer_free(wb_layer_t* self);

// Moves this layer's bone, and those of every layer below it, to where they are at
// this time. The parent's matrix moves them all.
void wb_layer_move_bones(wb_layer_t* self, float time, wb_matrix_t parent);
// Adds the triangles of the layers with this render order, here and below. Returns the
// next render order up that any of them has, or INT_MAX if there is none. That means a
// layer whose own render order is INT_MAX is never drawn.
int wb_layer_render_pass(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t parent, int order);

// Returns false and keeps the old name if the new one is missing or too long.
bool wb_layer_set_name(wb_layer_t* self, const char* name);
wb_layer_t* wb_layer_new_child(wb_layer_t* self);
wb_layer_t* wb_layer_find_layer_with_name(wb_layer_t* self, const char* search_name);

wb_animation_t* wb_layer_new_animation(wb_layer_t* self, const char* animation_name);
wb_animation_t* wb_layer_get_animation(wb_layer_t* self, const char* animation_name);
// The longest length, or zero if there is none, and the way to set them all. Both
// include every layer below.
float wb_layer_get_animation_length(wb_layer_t* self, const char* animation_name);
void wb_layer_set_animation_length(wb_layer_t* self, const char* animation_name, float length);
void wb_layer_add_animation_selection(wb_layer_t* self, const char* animation_name, float start_offset);
void wb_layer_reset_animation_selection(wb_layer_t* self, const char* animation_name);

#endif
