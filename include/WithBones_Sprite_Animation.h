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

#ifndef WithBones_Sprite_Animation_h
#define WithBones_Sprite_Animation_h

/*
 WithBones_Sprite_Animation
 Animation Data

 This is a helper class for WithBones_Sprite.
 */

#include "ObjCTypes.h"
#include "WithBones_Sprite_Animation_Frame.h"
#include "WithBones_Sprite_Animation_Keyframe.h"
#include "R_Dictionary.h"



typedef struct WithBones_Sprite_Animation WithBones_Sprite_Animation;

WithBones_Sprite_Animation* WithBones_Sprite_Animation_alloc(void);
WithBones_Sprite_Animation* WithBones_Sprite_Animation_reset(WithBones_Sprite_Animation* self);
WithBones_Sprite_Animation* WithBones_Sprite_Animation_free(WithBones_Sprite_Animation* self);


WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_newKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float keyframeTime);
void WithBones_Sprite_Animation_deleteKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float keyframeTime);
WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_closestKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float currentTime);
void WithBones_Sprite_Animation_updateCurrentFrame(WithBones_Sprite_Animation* self, WithBones_Sprite_Animation_Frame currentFrame[WithBones_Animation_Keyframe_Type_Size], float currentTime);
int WithBones_Sprite_Animation_keyframeCount(WithBones_Sprite_Animation* self);

void WithBones_Sprite_Animation_setLooping(WithBones_Sprite_Animation* self, bool doLoop);
bool WithBones_Sprite_Animation_getLooping(WithBones_Sprite_Animation* self);

void WithBones_Sprite_Animation_setLength(WithBones_Sprite_Animation* self, float length);
float WithBones_Sprite_Animation_getLength(WithBones_Sprite_Animation* self);


void WithBones_Sprite_Animation_setName(WithBones_Sprite_Animation* self, const char* name);
const char* WithBones_Sprite_Animation_getName(WithBones_Sprite_Animation* self);

R_Dictionary* WithBones_Sprite_Animation_toWhit(WithBones_Sprite_Animation* self, R_Dictionary* whit);
WithBones_Sprite_Animation* WithBones_Sprite_Animation_fromWhit(WithBones_Sprite_Animation* self, R_Dictionary* whit);


#endif /* WithBones_Sprite_Animation_h */
