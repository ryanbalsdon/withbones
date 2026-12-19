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

#ifndef WithBones_Sprite_Animation_Frame_h
#define WithBones_Sprite_Animation_Frame_h


/*
 WithBones_Sprite_Animation_Frame
 Animation Data

 This is a helper class for WithBones_Sprite.

 There may be a performance boost to convert this to a struct.
 */


typedef struct {
    float x;
	float y;
	float z;
}WithBones_Sprite_Animation_Frame;

WithBones_Sprite_Animation_Frame* WithBones_Sprite_Animation_Frame_alloc(void);
WithBones_Sprite_Animation_Frame* WithBones_Sprite_Animation_Frame_reset(WithBones_Sprite_Animation_Frame* self);
WithBones_Sprite_Animation_Frame* WithBones_Sprite_Animation_Frame_free(WithBones_Sprite_Animation_Frame* self);

void WithBones_Sprite_Animation_Frame_addFrame(WithBones_Sprite_Animation_Frame* self, WithBones_Sprite_Animation_Frame* toAdd);
void WithBones_Sprite_Animation_Frame_scaleFrame(WithBones_Sprite_Animation_Frame* self, WithBones_Sprite_Animation_Frame* toScaleBy);

#endif /* WithBones_Sprite_Animation_Frame_h */
