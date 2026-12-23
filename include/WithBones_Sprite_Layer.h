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

#ifndef WithBones_Sprite_Layer_h
#define WithBones_Sprite_Layer_h

/*
 WithBones_Sprite_Layer
 Sprite Data

 This is a helper class for WithBones_Sprite.
*/

#include "WithBones_Sprite_Animation.h"
#include "WithBones_Sprite_Mesh.h"
#include "WithBones_2DGL.h"

typedef enum {
	WithBones_Sprite_Layer_FollowMode_Independent = 0,
	WithBones_Sprite_Layer_FollowMode_LinkParent,
	WithBones_Sprite_Layer_FollowMode_LinkChild0,
	WithBones_Sprite_Layer_FollowMode_LinkChild1,
	WithBones_Sprite_Layer_FollowMode_LinkChild2,
	WithBones_Sprite_Layer_FollowMode_LinkChild3,
	WithBones_Sprite_Layer_FollowMode_FollowParent,
	WithBones_Sprite_Layer_FollowMode_FollowChild0,
	WithBones_Sprite_Layer_FollowMode_FollowChild1,
	WithBones_Sprite_Layer_FollowMode_FollowChild2,
	WithBones_Sprite_Layer_FollowMode_FollowChild3,
	WithBones_Sprite_Layer_FollowMode_Count
} WithBones_Sprite_Layer_FollowMode;

typedef struct WithBones_Sprite_Layer WithBones_Sprite_Layer;

WithBones_Sprite_Layer* WithBones_Sprite_Layer_alloc(void);
WithBones_Sprite_Layer* WithBones_Sprite_Layer_reset(WithBones_Sprite_Layer* self);
WithBones_Sprite_Layer* WithBones_Sprite_Layer_free(WithBones_Sprite_Layer* self);

void WithBones_Sprite_Layer_setName(WithBones_Sprite_Layer* self, const char* name);
WithBones_Sprite_Layer* WithBones_Sprite_Layer_newChild(WithBones_Sprite_Layer* self);
WithBones_Sprite_Layer* WithBones_Sprite_Layer_findLayerWithName(WithBones_Sprite_Layer* self, const char* searchName);

void WithBones_Sprite_Layer_setVertex(WithBones_Sprite_Layer* self, int vertexIndex, float x, float y, WithBones_Sprite_Layer_FollowMode followMode);

void WithBones_Sprite_Layer_setTime(WithBones_Sprite_Layer* self, float absoluteTime);
void WithBones_Sprite_Layer_advanceTime(WithBones_Sprite_Layer* self, float relativeTime);
// Where the layer's bone is at the current time, before the sprite's scale. Use it
// to attach other things to the bone. Borrowed until the layer is freed.
const WithBones_2DGL_Matrix* WithBones_Sprite_Layer_getMatrix(const WithBones_Sprite_Layer* self);
WithBones_Sprite_Mesh* WithBones_Sprite_Layer_renderToMesh(WithBones_Sprite_Layer* self, WithBones_Sprite_Mesh* mesh);

WithBones_Sprite_Animation* WithBones_Sprite_Layer_newAnimation(WithBones_Sprite_Layer* self, const char* animationName);
WithBones_Sprite_Animation* WithBones_Sprite_Layer_getAnimation(WithBones_Sprite_Layer* self, const char* animationName);

void WithBones_Sprite_Layer_addAnimationSelection(WithBones_Sprite_Layer* self, const char* animationName, float startTime);
void WithBones_Sprite_Layer_removeAnimationSelection(WithBones_Sprite_Layer* self, const char* animationName);
void WithBones_Sprite_Layer_resetAnimationSelection(WithBones_Sprite_Layer* self, const char* animationName);



#endif /* WithBones_Sprite_Layer_h */
