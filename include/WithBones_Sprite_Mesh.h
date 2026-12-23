#ifndef WITHBONES_SpriteMesh_h
#define WITHBONES_SpriteMesh_h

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
 WithBones_Sprite_Mesh
 Sprite Data

 This is a helper class for WithBones_Sprite. It's also used as a helper class
 for the particle rendering. It's used to create a mesh out of a list of
 triangles.
  */

#include "WithBones_Texture.h"

typedef struct WithBones_Sprite_Mesh WithBones_Sprite_Mesh;

WithBones_Sprite_Mesh* WithBones_Sprite_Mesh_alloc(void);
WithBones_Sprite_Mesh* WithBones_Sprite_Mesh_reset(WithBones_Sprite_Mesh* self);
WithBones_Sprite_Mesh* WithBones_Sprite_Mesh_free(WithBones_Sprite_Mesh* self);

// Borrowed buffers contain XYZ, UV and premultiplied RGBA values, valid until the next mesh update.
int WithBones_Sprite_Mesh_vertexCount(const WithBones_Sprite_Mesh* self);
const float* WithBones_Sprite_Mesh_getVertexBuffer(const WithBones_Sprite_Mesh* self);
const float* WithBones_Sprite_Mesh_getTexCoordBuffer(const WithBones_Sprite_Mesh* self);
const float* WithBones_Sprite_Mesh_getColourBuffer(const WithBones_Sprite_Mesh* self);

void WithBones_Sprite_Mesh_beginCompiling(WithBones_Sprite_Mesh* self);
void WithBones_Sprite_Mesh_endCompiling(WithBones_Sprite_Mesh* self);

// Colours have separate alpha here. The mesh stores them premultiplied.
void WithBones_Sprite_Mesh_addVertices(WithBones_Sprite_Mesh* self, float* vertices, float* tex, float* colours, int count);
// Adds two triangles that show the whole texture.
void WithBones_Sprite_Mesh_addRect(WithBones_Sprite_Mesh* self, WithBones_Rect rect, const float colour[4]);

// The smallest rectangle around every vertex.
WithBones_Rect WithBones_Sprite_Mesh_bounds(const WithBones_Sprite_Mesh* self);

void WithBones_Sprite_Mesh_renderWireframe(WithBones_Sprite_Mesh* self);
void WithBones_Sprite_Mesh_renderWithTexID(WithBones_Sprite_Mesh* self, int textureID);

// Draws into width * height RGBA floats without OpenGL. Colours are
// premultiplied by alpha. The pixel at (x, y) starts at data[4 * (x * height + y)],
// with y pointing up. renderToData shows one unit from bottom to top.
void WithBones_Sprite_Mesh_renderToData(WithBones_Sprite_Mesh* self, float* data, WithBones_Size size, WithBones_Texture* texture);
void WithBones_Sprite_Mesh_renderRectToData(WithBones_Sprite_Mesh* self, WithBones_Rect rect, float* data, WithBones_Size size, WithBones_Image image);

void WithBones_Sprite_Mesh_changeCapacityTo(WithBones_Sprite_Mesh* self, int newCapacity);
void WithBones_Sprite_Mesh_increaseCapacityTo(WithBones_Sprite_Mesh* self, int newCapacity);



#endif /* WITHBONES_SpriteMesh_h */
