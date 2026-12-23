/*
 *    Copyright 2026 Ryan Balsdon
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

#ifndef WB_FONT_H
#define WB_FONT_H

/*
 wb_font
 Text

 Draws the letters of a TrueType font into one image, once. After that, a line
 of text is just textured rectangles in a wb_mesh_t, so it can be
 rebuilt every frame, blown apart by a wb_blaster_t and hit by
 anything in wb_collision_t.

 A font never allocates. It lives in memory that you supply, so there is nothing
 to free. Text is UTF-8, y points up and nothing here needs OpenGL.
 */

#include <withbones/matrix.h>
#include <withbones/mesh.h>
#include <stddef.h>

typedef struct wb_font wb_font_t;

// Builds a font inside the memory. The font borrows the memory and the TTF file,
// so keep both for as long as you use it.
//
// Height is in pixels, from the top of the tallest letter to the bottom of the
// lowest. Bake at the largest size you draw, because enlarged letters blur.
// Only the listed characters are drawn. NULL means the printable ASCII ones.
//
// Allow about 3 * height * height bytes for each character, plus 256 KB to work
// in. Returns NULL if the memory is too small or the file is not a TrueType font.
//
// Only use font files you trust. A damaged one can read outside its own data.
// WOFF2 files are not supported, and variable fonts only show their default style.
wb_font_t* wb_font_bake(void* memory, size_t size, const void* ttf, float height, const char* characters);

// White letters on a clear background, to use as the texture of the text's mesh.
wb_image_t wb_font_get_image(const wb_font_t* self);

// How far one line of text reaches, in the same units as the height.
float wb_font_text_width(const wb_font_t* self, const char* text, float height);

// Adds one line of text to a mesh that is being compiled, and returns its width.
// The baseline is what the letters stand on, starting at the left. Characters
// that were not baked are left out. The placement moves, turns and stretches the
// text, for example with a bone from wb_layer_get_matrix. It can be
// NULL. The mesh only allocates when it holds more than it ever has before.
float wb_font_add_text(const wb_font_t* self, wb_mesh_t* mesh, const char* text, float height,
                       wb_point_t baseline, const float colour[4], const wb_matrix_t* placement);

#endif
