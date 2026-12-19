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

#include "WithBones_Sprite_Animation_Keyframe.h"
#include "ObjCTypes.h"
#include <stdlib.h>


WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_alloc(void) {
	WithBones_Sprite_Animation_Keyframe* keyframe = (WithBones_Sprite_Animation_Keyframe*)calloc(1,sizeof(WithBones_Sprite_Animation_Keyframe));

	keyframe->active = YES;

	return keyframe;
}

WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_reset(WithBones_Sprite_Animation_Keyframe* self) {
    self->active = YES;
	self->easeIn = NO;
	self->easeOut = NO;
	self->x = 0.0f;
	self->y = 0.0f;
	self->z = 0.0f;

	self->time = 0.0f;

    self->type = 0;

    return self;
}

WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_free(WithBones_Sprite_Animation_Keyframe* self) {
    free(self);
    return NULL;
}

R_Dictionary* WithBones_Sprite_Animation_Keyframe_toWhit(WithBones_Sprite_Animation_Keyframe* self, R_Dictionary* whit) {
	whit = R_Dictionary_reset(whit);
	if (R_Dictionary_setFloat(whit, "x", self->x) == false) return NULL;
	if (R_Dictionary_setFloat(whit, "y", self->y) == false) return NULL;
	if (R_Dictionary_setFloat(whit, "z", self->z) == false) return NULL;
	if (R_Dictionary_setFloat(whit, "time", self->time) == false) return NULL;

	if (R_Dictionary_setInt(whit, "active", self->active) == false) return NULL;
	if (R_Dictionary_setInt(whit, "easeIn", self->easeIn) == false) return NULL;
	if (R_Dictionary_setInt(whit, "easeOut", self->easeOut) == false) return NULL;

	if (R_Dictionary_setInt(whit, "type", self->type) == false) return NULL;


	return whit;
}

WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_fromWhit(WithBones_Sprite_Animation_Keyframe* self, R_Dictionary* whit) {
	self->x = R_Dictionary_getFloat(whit, "x");
	self->y = R_Dictionary_getFloat(whit, "y");
	self->z = R_Dictionary_getFloat(whit, "z");
	self->time = R_Dictionary_getFloat(whit, "time");

	self->active = R_Dictionary_getInt(whit, "active");
	self->easeIn = R_Dictionary_getInt(whit, "easeIn");
	self->easeOut = R_Dictionary_getInt(whit, "easeOut");

	self->type = R_Dictionary_getInt(whit, "type");

	return self;
}
