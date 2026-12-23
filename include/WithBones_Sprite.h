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

#ifndef WithBones_Sprite_h
#define WithBones_Sprite_h

#include "WithBones_Sprite_Layer.h"
#include <stddef.h>

// The sprite owns its layers, animations, mesh and optional texture.
// Pointers returned by the accessors are borrowed until reset, reload or free.
typedef struct WithBones_Sprite WithBones_Sprite;

WithBones_Sprite* WithBones_Sprite_alloc(void);
WithBones_Sprite* WithBones_Sprite_reset(WithBones_Sprite* self);
WithBones_Sprite* WithBones_Sprite_free(WithBones_Sprite* self);

// Pass JSON text, not a file path. The root is a sprite object with a layers
// array or a single layer object. A failed load returns NULL and leaves the
// sprite unchanged.
WithBones_Sprite* WithBones_Sprite_load(WithBones_Sprite* self, const char* text);
// Writes null-terminated JSON and returns its length without the terminator.
// Writing needs temporary room after the text. Allow an extra 1 KB, plus six
// times the longest name and 32 bytes per level of nested layers.
// Returns 0 if the buffer is too small, a number is not finite or a name is
// not UTF-8. Texture, time and animation selections are not saved.
size_t WithBones_Sprite_save(WithBones_Sprite* self, char* buffer, size_t size);

// Pass NULL for parentLayerName to create a top-level layer.
WithBones_Sprite_Layer* WithBones_Sprite_addLayer(WithBones_Sprite* self, const char* name, const char* parentLayerName);
WithBones_Sprite_Layer* WithBones_Sprite_getLayer(WithBones_Sprite* self, const char* name);
WithBones_Sprite_Animation* WithBones_Sprite_addAnimation(WithBones_Sprite* self, const char* name, const char* layerName);
WithBones_Sprite_Animation* WithBones_Sprite_getAnimation(WithBones_Sprite* self, const char* name, const char* layerName);

// The length is the longest matching track, or zero if missing.
// Setting it updates all matching tracks. Times are in seconds.
float WithBones_Sprite_getAnimationLength(WithBones_Sprite* self, const char* name);
void WithBones_Sprite_setAnimationLength(WithBones_Sprite* self, const char* name, float length);
// Adding an already selected animation keeps its original offset and applies it only once.
void WithBones_Sprite_addAnimationSelection(WithBones_Sprite* self, const char* name, float startOffset);
void WithBones_Sprite_removeAnimationSelection(WithBones_Sprite* self, const char* name);
void WithBones_Sprite_resetAnimationSelection(WithBones_Sprite* self, const char* name);
void WithBones_Sprite_advanceTime(WithBones_Sprite* self, float delta);
void WithBones_Sprite_setTime(WithBones_Sprite* self, float time);
void WithBones_Sprite_setScale(WithBones_Sprite* self, float scale);

// Rebuilds the sprite-owned mesh at the current time without an OpenGL context.
WithBones_Sprite_Mesh* WithBones_Sprite_renderToMesh(WithBones_Sprite* self);

#ifndef WITHBONES_MESH_ONLY
// Fills the grid with the sprite's unit square, whatever its scale.
// See WithBones_Sprite_Mesh_renderToData for the layout.
void WithBones_Sprite_renderToData(WithBones_Sprite* self, float* data, WithBones_Size size);

// Texture upload and on-screen rendering require a current OpenGL context.
bool WithBones_Sprite_loadTexture(WithBones_Sprite* self, const char* textureName);
WithBones_Texture* WithBones_Sprite_getTexture(WithBones_Sprite* self);
void WithBones_Sprite_render(WithBones_Sprite* self);
void WithBones_Sprite_renderAtPoint(WithBones_Sprite* self, WithBones_Point lowerLeft);
void WithBones_Sprite_renderWithCenter(WithBones_Sprite* self, WithBones_Point center);

#endif
#endif
