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

#ifndef WithBones_Sprite_Animation_Keyframe_h
#define WithBones_Sprite_Animation_Keyframe_h

#include "R_Dictionary.h"

/*
 WithBones_Sprite_Animation_Keyframe
 Animation Data

 This is a helper class for WithBones_Sprite.

 */

//This are used as array indexes so must begine with 0
typedef enum {
	WithBones_Animation_Keyframe_Type_Translation = 0,
	WithBones_Animation_Keyframe_Type_Rotation,
	WithBones_Animation_Keyframe_Type_RotationCentre,
	WithBones_Animation_Keyframe_Type_Scale,
	WithBones_Animation_Keyframe_Type_Colour,
	WithBones_Animation_Keyframe_Type_Alpha,
	WithBones_Animation_Keyframe_Type_Size //This must always be last!
} WithBones_Animation_Keyframe_Type;


typedef struct {
    int active;
	int easeIn;
	int easeOut;
	float x;
	float y;
	float z;

    int type;

	float time;
} WithBones_Sprite_Animation_Keyframe;

WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_alloc(void);
WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_reset(WithBones_Sprite_Animation_Keyframe* self);
WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_free(WithBones_Sprite_Animation_Keyframe* self);

R_Dictionary* WithBones_Sprite_Animation_Keyframe_toWhit(WithBones_Sprite_Animation_Keyframe* self, R_Dictionary* whit);
WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_fromWhit(WithBones_Sprite_Animation_Keyframe* self, R_Dictionary* whit);


#endif /* WithBones_Sprite_Animation_Keyframe_h */
