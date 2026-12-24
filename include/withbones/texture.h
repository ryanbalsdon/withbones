#ifndef WB_TEXTURE_H
#define WB_TEXTURE_H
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

/*
 wb_texture
 Image Loading and Rendering

 This class provides loading and drawing tools for flat images.
*/

#include <withbones/types.h>
#define WB_TEXTURE_RESOLUTION_MAX 1024
#define WB_FILENAME_LENGTH 256

typedef struct wb_texture wb_texture_t;

// Borrowed RGBA bytes from the top row down, with separate alpha. This needs
// neither OpenGL nor a texture. NULL pixels mean plain white.
typedef struct {
  const unsigned char* pixels;
  int width, height;
} wb_image_t;

wb_texture_t* wb_texture_alloc(void);
wb_texture_t* wb_texture_reset(wb_texture_t* self);
wb_texture_t* wb_texture_free(wb_texture_t* self);

// Init functions can load .png and .jpg. More might be supported by the APIs used.
// keep_data saves the data array. This uses more memory so is off by default. The particle system
// requires this but will re-load if it isn't available.
// wb_texture_load also loads a special .image file which has hard-coded settings for the texture.
void wb_texture_load(wb_texture_t* self, const char* texture_file_name);
void wb_texture_load_data(wb_texture_t* self, const char* texture_file_name, int keep_data);

// Copies the pixels, for images made in memory such as a wb_font_t's.
void wb_texture_load_image(wb_texture_t* self, wb_image_t image);

// Returns the data array. If the data array is null, it's first re-loaded.
unsigned int wb_texture_get_id(const wb_texture_t* self);
void* wb_texture_get_data(wb_texture_t* self);
wb_image_t wb_texture_get_image(wb_texture_t* self);

wb_size_t wb_texture_size(wb_texture_t* self);
wb_size_t wb_texture_scale(wb_texture_t* self);

// Render functions
// Terminalogy:
//  point -- center of the image
//  atlas -- a rectangle specifying a smaller part of the texture to draw. Used when many smaller textures are
//  combined into one
void wb_texture_render(wb_texture_t* self);
void wb_texture_render_at_point(wb_texture_t* self, wb_point_t point);
void wb_texture_render_with_rect(wb_texture_t* self, wb_rect_t rect);
void wb_texture_render_with_atlas_rect(wb_texture_t* self, wb_rect_t vert_rect, wb_rect_t tex_rect);
void wb_texture_render_with_width(wb_texture_t* self, float width);
void wb_texture_render_at_point_with_width(wb_texture_t* self, float width, wb_point_t point);

#endif
