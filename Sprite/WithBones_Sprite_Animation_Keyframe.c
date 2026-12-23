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
#include "../internal/WithBones_JSON.h"
#include "ObjCTypes.h"
#include <stdlib.h>


WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_alloc(void) {
	WithBones_Sprite_Animation_Keyframe* keyframe = (WithBones_Sprite_Animation_Keyframe*)calloc(1,sizeof(WithBones_Sprite_Animation_Keyframe));

	if (keyframe) keyframe->active = YES;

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

bool WithBones_Sprite_Animation_Keyframe_toJSON(const WithBones_Sprite_Animation_Keyframe* self, yyjson_mut_doc* doc, yyjson_mut_val* object) {
	return yyjson_mut_obj_add_float(doc, object, "x", self->x) &&
		yyjson_mut_obj_add_float(doc, object, "y", self->y) &&
		yyjson_mut_obj_add_float(doc, object, "z", self->z) &&
		yyjson_mut_obj_add_float(doc, object, "time", self->time) &&
		yyjson_mut_obj_add_int(doc, object, "active", self->active) &&
		yyjson_mut_obj_add_int(doc, object, "easeIn", self->easeIn) &&
		yyjson_mut_obj_add_int(doc, object, "easeOut", self->easeOut) &&
		yyjson_mut_obj_add_int(doc, object, "type", self->type);
}

WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_Keyframe_fromJSON(WithBones_Sprite_Animation_Keyframe* self, yyjson_val* object) {
	self->x = wb_getFloat(object, "x");
	self->y = wb_getFloat(object, "y");
	self->z = wb_getFloat(object, "z");
	self->time = wb_getFloat(object, "time");

	self->active = wb_getInt(object, "active");
	self->easeIn = wb_getInt(object, "easeIn");
	self->easeOut = wb_getInt(object, "easeOut");

	self->type = wb_getInt(object, "type");

	return self;
}
