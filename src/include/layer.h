// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_LAYER_H
#define WB_LAYER_H

#include <withbones/sprite.h>

wb_layer_t* wb_layer_alloc(void);
wb_layer_t* wb_layer_free(wb_layer_t* self);

void wb_layer_set_name(wb_layer_t* self, const char* name);
wb_layer_t* wb_layer_new_child(wb_layer_t* self);
wb_layer_t* wb_layer_child_at(wb_layer_t* self, int index);
wb_layer_t* wb_layer_find_layer_with_name(wb_layer_t* self, const char* search_name);

wb_animation_t* wb_layer_new_animation(wb_layer_t* self, const char* animation_name);
wb_animation_t* wb_layer_get_animation(wb_layer_t* self, const char* animation_name);
void wb_layer_add_animation_selection(wb_layer_t* self, const char* animation_name, float start_time);
void wb_layer_reset_animation_selection(wb_layer_t* self, const char* animation_name);

// Poses the layer and its children on top of the parent's matrix.
void wb_layer_set_time(wb_layer_t* self, float time, wb_matrix_t parent);
// Append a draw pass and find the next occupied order across all roots.
void wb_layer_render_pass(wb_layer_t* self, wb_mesh_t* mesh, wb_matrix_t parent, int order, int* next);

#endif
