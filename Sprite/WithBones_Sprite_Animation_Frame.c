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

#include <stdlib.h>
#include "WithBones_Sprite_Animation_Frame.h"


WithBones_Sprite_Animation_Frame* WithBones_Sprite_Animation_Frame_alloc(void) {
	WithBones_Sprite_Animation_Frame* self = (WithBones_Sprite_Animation_Frame*)calloc(1,sizeof(WithBones_Sprite_Animation_Frame));
	return self;
}
WithBones_Sprite_Animation_Frame* WithBones_Sprite_Animation_Frame_reset(WithBones_Sprite_Animation_Frame* self) {
    self->x = 0.0f;
	self->y = 0.0f;
	self->z = 0.0f;

	return self;
}
WithBones_Sprite_Animation_Frame* WithBones_Sprite_Animation_Frame_free(WithBones_Sprite_Animation_Frame* self) {
	free(self);
	return NULL;
}

void WithBones_Sprite_Animation_Frame_addFrame(WithBones_Sprite_Animation_Frame* self, WithBones_Sprite_Animation_Frame* toAdd) {
	self->x += toAdd->x;
	self->y += toAdd->y;
	self->z += toAdd->z;
}

void WithBones_Sprite_Animation_Frame_scaleFrame(WithBones_Sprite_Animation_Frame* self, WithBones_Sprite_Animation_Frame* toScaleBy) {
	self->x *= toScaleBy->x;
	self->y *= toScaleBy->y;
	self->z *= toScaleBy->z;
}
