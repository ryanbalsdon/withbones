/*
 *    Copyright 2014 Ryan Balsdon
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

#ifndef WB_SPRITE_H
#define WB_SPRITE_H

#include <withbones/layer.h>
#include <stddef.h>

// The sprite owns its layers, animations, mesh and optional texture.
// Pointers returned by the accessors are borrowed until reset, reload or free.
typedef struct wb_sprite wb_sprite_t;

wb_sprite_t* wb_sprite_alloc(void);
wb_sprite_t* wb_sprite_reset(wb_sprite_t* self);
wb_sprite_t* wb_sprite_free(wb_sprite_t* self);

// Pass JSON text, not a file path. The root is a sprite object with a layers
// array or a single layer object. A failed load returns NULL and leaves the
// sprite unchanged.
wb_sprite_t* wb_sprite_load(wb_sprite_t* self, const char* text);
// Writes null-terminated JSON and returns its length without the terminator.
// Writing needs temporary room after the text. Allow an extra 1 KB, plus six
// times the longest name and 32 bytes per level of nested layers.
// Returns 0 if the buffer is too small, a number is not finite or a name is
// not UTF-8. Texture, time and animation selections are not saved.
size_t wb_sprite_save(wb_sprite_t* self, char* buffer, size_t size);

// Pass NULL for parent_layer_name to create a top-level layer.
wb_layer_t* wb_sprite_add_layer(wb_sprite_t* self, const char* name, const char* parent_layer_name);
wb_layer_t* wb_sprite_get_layer(wb_sprite_t* self, const char* name);
wb_animation_t* wb_sprite_add_animation(wb_sprite_t* self, const char* name, const char* layer_name);
wb_animation_t* wb_sprite_get_animation(wb_sprite_t* self, const char* name, const char* layer_name);

// The length is the longest matching track, or zero if missing.
// Setting it updates all matching tracks. Times are in seconds.
float wb_sprite_get_animation_length(wb_sprite_t* self, const char* name);
void wb_sprite_set_animation_length(wb_sprite_t* self, const char* name, float length);
// Adding an already selected animation keeps its original offset and applies it only once.
void wb_sprite_add_animation_selection(wb_sprite_t* self, const char* name, float start_offset);
void wb_sprite_remove_animation_selection(wb_sprite_t* self, const char* name);
void wb_sprite_reset_animation_selection(wb_sprite_t* self, const char* name);
void wb_sprite_advance_time(wb_sprite_t* self, float delta);
void wb_sprite_set_time(wb_sprite_t* self, float time);
void wb_sprite_set_scale(wb_sprite_t* self, float scale);

// Rebuilds the sprite-owned mesh at the current time without an OpenGL context.
wb_mesh_t* wb_sprite_render_to_mesh(wb_sprite_t* self);

#ifndef WB_MESH_ONLY
// Fills the grid with the sprite's unit square, whatever its scale.
// See wb_mesh_render_to_data for the layout.
void wb_sprite_render_to_data(wb_sprite_t* self, float* data, wb_size_t size);

// Texture upload and on-screen rendering require a current OpenGL context.
bool wb_sprite_load_texture(wb_sprite_t* self, const char* texture_name);
wb_texture_t* wb_sprite_get_texture(wb_sprite_t* self);
void wb_sprite_render(wb_sprite_t* self);
void wb_sprite_render_at_point(wb_sprite_t* self, wb_point_t lower_left);
void wb_sprite_render_with_center(wb_sprite_t* self, wb_point_t center);

#endif
#endif
