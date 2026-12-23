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

#include "WithBones_Sprite_Animation.h"
#include "ObjCTypes.h"
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../internal/WithBones_JSON.h"
#include "../internal/WithBones_Storage.h"


WB_DEFINE_ARRAY(Keyframes, WithBones_Sprite_Animation_Keyframe*)

struct WithBones_Sprite_Animation {
    float length;
    bool doLoop;

	Keyframes keyframes;
	char* name;
};

void WithBones_Sprite_Animation_updateFrameToBlend(WithBones_Sprite_Animation* self, WithBones_Sprite_Animation_Frame* frame,
		WithBones_Sprite_Animation_Keyframe* keyframe0, WithBones_Sprite_Animation_Keyframe* keyframe1, float currentTime, WithBones_Animation_Keyframe_Type keyframeType);
WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_nextOrCurrentKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float currentTime);
WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_previousOrCurrentKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float currentTime);


static void freeKeyframes(WithBones_Sprite_Animation* self) {
	for (int i = 0; i < self->keyframes.count; ++i)
		WithBones_Sprite_Animation_Keyframe_free(self->keyframes.items[i]);
	free(self->keyframes.items);
	self->keyframes = (Keyframes){0};
}

WithBones_Sprite_Animation* WithBones_Sprite_Animation_alloc(void) {
	WithBones_Sprite_Animation* self = calloc(1, sizeof(*self));
	if (!self) return NULL;
	if (!wb_setString(&self->name, "Unnamed Animation")) {
		free(self);
		return NULL;
	}
	self->length = 2.0f;
	return self;
}

WithBones_Sprite_Animation* WithBones_Sprite_Animation_reset(WithBones_Sprite_Animation* self) {
	freeKeyframes(self);
	self->length = 2.0f;
	self->doLoop = NO;

	WithBones_Sprite_Animation_setName(self, "Unnamed Animation");

	return self;
}
WithBones_Sprite_Animation* WithBones_Sprite_Animation_free(WithBones_Sprite_Animation* self) {
	freeKeyframes(self);
	free(self->name);
    free(self);

    return NULL;
}

void WithBones_Sprite_Animation_setName(WithBones_Sprite_Animation* self, const char* name) {
	wb_setString(&self->name, name);
}
const char* WithBones_Sprite_Animation_getName(WithBones_Sprite_Animation* self) {
	return self->name;
}

void WithBones_Sprite_Animation_setLooping(WithBones_Sprite_Animation* self, bool doLoop) {
	self->doLoop = doLoop;
}

bool WithBones_Sprite_Animation_getLooping(WithBones_Sprite_Animation* self) {
	return self->doLoop;
}


WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_newKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float keyframeTime) {

	if (!Keyframes_reserveOne(&self->keyframes)) return NULL;
	WithBones_Sprite_Animation_Keyframe* newKeyframe = WithBones_Sprite_Animation_Keyframe_alloc();
	if (!newKeyframe) return NULL;
	self->keyframes.items[self->keyframes.count++] = newKeyframe;
	newKeyframe->time = keyframeTime;
    newKeyframe->type = keyframeType;

	return newKeyframe;
}

void WithBones_Sprite_Animation_deleteKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float keyframeTime) {
	WithBones_Sprite_Animation_Keyframe* keyframeToDelete = WithBones_Sprite_Animation_closestKeyframe(self, keyframeType, keyframeTime);
	if (!keyframeToDelete) return;
	Keyframes* keys = &self->keyframes;
	for (int i = 0; i < keys->count; ++i) {
		if (keys->items[i] != keyframeToDelete) continue;
		WithBones_Sprite_Animation_Keyframe_free(keyframeToDelete);
		keys->count--;
		memmove(&keys->items[i], &keys->items[i + 1], (keys->count - i) * sizeof(*keys->items));
		return;
	}
}


WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_closestKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float currentTime) {

	float keyframeDistance = self->length;
	WithBones_Sprite_Animation_Keyframe* NextKeyframe = nil;
	if (self->keyframes.count == 0) return nil;

    for (int i=0; i<self->keyframes.count; i++) {
        WithBones_Sprite_Animation_Keyframe* keyframe = self->keyframes.items[i];
        if (keyframe->type != keyframeType)
            continue;

        float dist = fabsf(currentTime - keyframe->time);
		if (dist < keyframeDistance) {
			keyframeDistance = dist;
			NextKeyframe = keyframe;
		}
	}

	return NextKeyframe;
}

WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_nextOrCurrentKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float currentTime) {

	float NextKeyframeTime = self->length;
	WithBones_Sprite_Animation_Keyframe* NextKeyframe = nil;
    if (self->keyframes.count == 0) return nil;

    for (int i=0; i<self->keyframes.count; i++) {
        WithBones_Sprite_Animation_Keyframe* keyframe = self->keyframes.items[i];
        if (keyframe->type != keyframeType)
            continue;

        if (keyframe->time >= currentTime && keyframe->time <= NextKeyframeTime) {
			NextKeyframeTime = keyframe->time;
			NextKeyframe = keyframe;
		}
	}

	return NextKeyframe;

}

WithBones_Sprite_Animation_Keyframe* WithBones_Sprite_Animation_previousOrCurrentKeyframe(WithBones_Sprite_Animation* self, WithBones_Animation_Keyframe_Type keyframeType, float currentTime) {

	float NextKeyframeTime = 0.0f;
	WithBones_Sprite_Animation_Keyframe* NextKeyframe = nil;
    if (self->keyframes.count == 0) return nil;


    for (int i=0; i<self->keyframes.count; i++) {
        WithBones_Sprite_Animation_Keyframe* keyframe = self->keyframes.items[i];
        if (keyframe->type != keyframeType)
            continue;

        if (keyframe->time <= currentTime && keyframe->time >= NextKeyframeTime) {
			NextKeyframeTime = keyframe->time;
			NextKeyframe = keyframe;
		}
	}

	return NextKeyframe;
}

void WithBones_Sprite_Animation_updateCurrentFrame(WithBones_Sprite_Animation* self, WithBones_Sprite_Animation_Frame currentFrame[WithBones_Animation_Keyframe_Type_Size], float currentTime) {
	if (self->doLoop && self->length > 0 && currentTime >= self->length)
		currentTime = fmodf(currentTime, self->length);

	for (int i=0; i<WithBones_Animation_Keyframe_Type_Size; i++) {
		WithBones_Sprite_Animation_Keyframe* nextKeyframe = WithBones_Sprite_Animation_nextOrCurrentKeyframe(self,i, currentTime);
		WithBones_Sprite_Animation_Keyframe* previousKeyframe = WithBones_Sprite_Animation_previousOrCurrentKeyframe(self, i, currentTime);

		WithBones_Sprite_Animation_updateFrameToBlend(self, &currentFrame[i], previousKeyframe, nextKeyframe, currentTime, i);
	}
}


void WithBones_Sprite_Animation_updateFrameToBlend(WithBones_Sprite_Animation* self, WithBones_Sprite_Animation_Frame* newFrame,
			WithBones_Sprite_Animation_Keyframe* keyframe0, WithBones_Sprite_Animation_Keyframe* keyframe1,
			float currentTime, WithBones_Animation_Keyframe_Type keyframeType) {


	float distance, point0, point1;

	if (keyframe0 != nil && keyframe1 == nil) {
		newFrame->x = keyframe0->x;
		newFrame->y = keyframe0->y;
		newFrame->z = keyframe0->z;
		return;
	}
	if (keyframe0 == nil && keyframe1 != nil) {
		newFrame->x = keyframe1->x;
		newFrame->y = keyframe1->y;
		newFrame->z = keyframe1->z;
		return;
	}
	else if (keyframe0 == nil && keyframe1 == nil) {
		if ((keyframeType == WithBones_Animation_Keyframe_Type_Colour) ||
			(keyframeType == WithBones_Animation_Keyframe_Type_Alpha) ||
			(keyframeType == WithBones_Animation_Keyframe_Type_Scale)) {
			newFrame->x = 1.0f;
			newFrame->y = 1.0f;
			newFrame->z = 1.0f;
		}
		else {
			newFrame->x = 0.0f;
			newFrame->y = 0.0f;
			newFrame->z = 0.0f;
		}
		return;
	}

	float timeLast = keyframe0->time;
	float timeNext = keyframe1->time;
	float timeRatio = 0.0f;
	if ((timeNext - timeLast) == 0) timeRatio = 0.0f;
	else timeRatio = (currentTime - timeLast) / (timeNext - timeLast);
	for (int i=0; i<3; i++) {
		if (i==0) {
			point0 = keyframe0->x;
			point1 = keyframe1->x;
		}
		else if (i==1) {
			point0 = keyframe0->y;
			point1 = keyframe1->y;
		}
		else if (i==2) {
			point0 = keyframe0->z;
			point1 = keyframe1->z;
		}

		float distanceRatio = timeRatio;
		if (keyframe0->easeOut == YES && keyframe1->easeIn == NO)
			distanceRatio = 1.0f - cosf(timeRatio*(float)M_PI/2.0f);
		else if (keyframe0->easeOut == NO && keyframe1->easeIn == YES)
			distanceRatio = sinf(timeRatio*(float)M_PI/2.0f);
		else if (keyframe0->easeOut == YES && keyframe1->easeIn == YES)
			distanceRatio = 0.5f - 0.5f*cosf(timeRatio*(float)M_PI);
		distance = point1 - point0;

		if (i==0) newFrame->x = point0 + distanceRatio*distance;
		else if (i==1) newFrame->y = point0 + distanceRatio*distance;
		else if (i==2) newFrame->z = point0 + distanceRatio*distance;
	}

}

void WithBones_Sprite_Animation_setLength(WithBones_Sprite_Animation* self, float length) {
	self->length = length;
}
float WithBones_Sprite_Animation_getLength(WithBones_Sprite_Animation* self) {
	return self->length;
}


int WithBones_Sprite_Animation_keyframeCount(WithBones_Sprite_Animation* self) {
	return self->keyframes.count;
}

bool WithBones_Sprite_Animation_toJSON(WithBones_Sprite_Animation* self, yyjson_mut_doc* doc, yyjson_mut_val* object) {
	if (!yyjson_mut_obj_add_str(doc, object, "name", self->name) ||
		!yyjson_mut_obj_add_float(doc, object, "length", self->length) ||
		!yyjson_mut_obj_add_int(doc, object, "doLoop", self->doLoop)) return false;

	yyjson_mut_val* keyframes = yyjson_mut_obj_add_arr(doc, object, "keyframes");
	for (int i=0; i<self->keyframes.count; i++) {
		yyjson_mut_val* keyframe = yyjson_mut_arr_add_obj(doc, keyframes);
		if (!keyframe || !WithBones_Sprite_Animation_Keyframe_toJSON(self->keyframes.items[i], doc, keyframe)) return false;
	}
	return keyframes != NULL;
}

WithBones_Sprite_Animation* WithBones_Sprite_Animation_fromJSON(WithBones_Sprite_Animation* self, yyjson_val* object) {
	const char* name = yyjson_get_str(yyjson_obj_get(object, "name"));
	if (!name) return NULL;
	WithBones_Sprite_Animation_reset(self);
	WithBones_Sprite_Animation_setName(self, name);
	self->length = wb_getFloat(object, "length");
	self->doLoop = wb_getInt(object, "doLoop");

	size_t i, count;
	yyjson_val* data;
	yyjson_arr_foreach(yyjson_obj_get(object, "keyframes"), i, count, data) {
		WithBones_Sprite_Animation_Keyframe* keyframe = WithBones_Sprite_Animation_newKeyframe(self, 0, 0.0f);
		if (!keyframe || !WithBones_Sprite_Animation_Keyframe_fromJSON(keyframe, data)) return NULL;
	}

	return self;
}
