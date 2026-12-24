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

#ifndef WB_LAYER_H
#define WB_LAYER_H

/*
 wb_layer
 Sprite Data

 This is a helper class for wb_sprite_t.
*/

#include <withbones/animation.h>
#include <withbones/mesh.h>
#include <withbones/matrix.h>

typedef enum {
  WB_FOLLOW_MODE_INDEPENDENT = 0,
  WB_FOLLOW_MODE_LINK_PARENT,
  WB_FOLLOW_MODE_LINK_CHILD0,
  WB_FOLLOW_MODE_LINK_CHILD1,
  WB_FOLLOW_MODE_LINK_CHILD2,
  WB_FOLLOW_MODE_LINK_CHILD3,
  WB_FOLLOW_MODE_FOLLOW_PARENT,
  WB_FOLLOW_MODE_FOLLOW_CHILD0,
  WB_FOLLOW_MODE_FOLLOW_CHILD1,
  WB_FOLLOW_MODE_FOLLOW_CHILD2,
  WB_FOLLOW_MODE_FOLLOW_CHILD3,
  WB_FOLLOW_MODE_COUNT
} wb_follow_mode_t;

typedef struct wb_layer wb_layer_t;

wb_layer_t* wb_layer_alloc(void);
wb_layer_t* wb_layer_reset(wb_layer_t* self);
wb_layer_t* wb_layer_free(wb_layer_t* self);

void wb_layer_set_name(wb_layer_t* self, const char* name);
wb_layer_t* wb_layer_new_child(wb_layer_t* self);
wb_layer_t* wb_layer_find_layer_with_name(wb_layer_t* self, const char* search_name);

void wb_layer_set_vertex(wb_layer_t* self, int vertex_index, float x, float y, wb_follow_mode_t follow_mode);

void wb_layer_set_time(wb_layer_t* self, float absolute_time);
void wb_layer_advance_time(wb_layer_t* self, float relative_time);
// Where the layer's bone is at the current time, before the sprite's scale. Use it
// to attach other things to the bone. Borrowed until the layer is freed.
const wb_matrix_t* wb_layer_get_matrix(const wb_layer_t* self);
wb_mesh_t* wb_layer_render_to_mesh(wb_layer_t* self, wb_mesh_t* mesh);

wb_animation_t* wb_layer_new_animation(wb_layer_t* self, const char* animation_name);
wb_animation_t* wb_layer_get_animation(wb_layer_t* self, const char* animation_name);

void wb_layer_add_animation_selection(wb_layer_t* self, const char* animation_name, float start_time);
void wb_layer_remove_animation_selection(wb_layer_t* self, const char* animation_name);
void wb_layer_reset_animation_selection(wb_layer_t* self, const char* animation_name);

#endif /* WB_LAYER_H */
