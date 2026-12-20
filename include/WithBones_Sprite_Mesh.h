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

// Borrowed buffers contain XYZ and UV values respectively, valid until the next mesh update.
int WithBones_Sprite_Mesh_vertexCount(const WithBones_Sprite_Mesh* self);
const float* WithBones_Sprite_Mesh_getVertexBuffer(const WithBones_Sprite_Mesh* self);
const float* WithBones_Sprite_Mesh_getTexCoordBuffer(const WithBones_Sprite_Mesh* self);

void WithBones_Sprite_Mesh_beginCompiling(WithBones_Sprite_Mesh* self);
void WithBones_Sprite_Mesh_endCompiling(WithBones_Sprite_Mesh* self);

void WithBones_Sprite_Mesh_addVertices(WithBones_Sprite_Mesh* self, float* vertices, float* tex, float* colours, int count);

void WithBones_Sprite_Mesh_renderWireframe(WithBones_Sprite_Mesh* self);
void WithBones_Sprite_Mesh_renderWithTexID(WithBones_Sprite_Mesh* self, int textureID);
void WithBones_Sprite_Mesh_renderToData(WithBones_Sprite_Mesh* self, float* data, WithBones_Size size, WithBones_Texture* texture);

void WithBones_Sprite_Mesh_changeCapacityTo(WithBones_Sprite_Mesh* self, int newCapacity);
void WithBones_Sprite_Mesh_increaseCapacityTo(WithBones_Sprite_Mesh* self, int newCapacity);

void WithBones_Sprite_Mesh_renderMeshWithRect(WithBones_Sprite_Mesh* self, WithBones_Texture* texture, WithBones_Rect rect);


#endif /* WITHBONES_SpriteMesh_h */
