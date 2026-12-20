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

#ifndef WithBones_Sprite_AnimationController_h
#define WithBones_Sprite_AnimationController_h


/*
 WithBones_Sprite_AnimationController
 Animation Data Controller

 This is a helper class for WithBones_Sprite.
 */

#include "WithBones_Sprite_Animation.h"

typedef struct WithBones_Sprite_AnimationController WithBones_Sprite_AnimationController;

WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_alloc(void);
WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_reset(WithBones_Sprite_AnimationController* self);
WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_free(WithBones_Sprite_AnimationController* self);

WithBones_Sprite_Animation* WithBones_Sprite_AnimationController_newAnimation(WithBones_Sprite_AnimationController* self, const char* animationName);
WithBones_Sprite_Animation* WithBones_Sprite_AnimationController_getAnimation(WithBones_Sprite_AnimationController* self, const char* animationName);
int WithBones_Sprite_AnimationController_animationCount(WithBones_Sprite_AnimationController* self);

// Adding an already selected animation keeps its original offset and applies it only once.
void WithBones_Sprite_AnimationController_addSelection(WithBones_Sprite_AnimationController* self, const char* animationName, float startTime);
void WithBones_Sprite_AnimationController_removeSelection(WithBones_Sprite_AnimationController* self, const char* animationName);
void WithBones_Sprite_AnimationController_resetSelection(WithBones_Sprite_AnimationController* self, const char* animationName);
int WithBones_Sprite_AnimationController_selectionCount(WithBones_Sprite_AnimationController* self);

void WithBones_Sprite_AnimationController_updateCurrentFrame(WithBones_Sprite_AnimationController* self, WithBones_Sprite_Animation_Frame currentFrame[WithBones_Animation_Keyframe_Type_Size], float currentTime);

R_Dictionary* WithBones_Sprite_AnimationController_toWhit(WithBones_Sprite_AnimationController* self, R_Dictionary* whit);
WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_fromWhit(WithBones_Sprite_AnimationController* self, R_Dictionary* whit);


#endif /* WithBones_Sprite_AnimationController_h */
