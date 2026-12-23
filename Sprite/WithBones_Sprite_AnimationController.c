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
#include <string.h>
#include <stdio.h>
#include "ObjCTypes.h"
#include "WithBones_Sprite_AnimationController.h"
#include "../internal/WithBones_JSON.h"
#include "../internal/WithBones_Storage.h"

typedef struct {
    int index;
    float startOffset;
 } WithBones_Sprite_AnimationController_Selection;

WB_DEFINE_ARRAY(Selections, WithBones_Sprite_AnimationController_Selection)
WB_DEFINE_ARRAY(Animations, WithBones_Sprite_Animation*)

struct WithBones_Sprite_AnimationController {
    Selections selections;
    Animations animations;
};

int WithBones_Sprite_AnimationController_getAnimationIndex(WithBones_Sprite_AnimationController* self, const char* animationName);



WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_alloc(void) {
    return calloc(1, sizeof(WithBones_Sprite_AnimationController));
}

WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_reset(WithBones_Sprite_AnimationController* self) {
    for (int i = 0; i < self->animations.count; ++i)
        WithBones_Sprite_Animation_free(self->animations.items[i]);
    free(self->animations.items);
    free(self->selections.items);
    self->animations = (Animations){0};
    self->selections = (Selections){0};
    return self;
}

WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_free(WithBones_Sprite_AnimationController* self) {
    WithBones_Sprite_AnimationController_reset(self);
    free(self);
    return NULL;
}

static WithBones_Sprite_Animation* appendAnimation(WithBones_Sprite_AnimationController* self) {
    if (!Animations_reserveOne(&self->animations)) return NULL;
    WithBones_Sprite_Animation* animation = WithBones_Sprite_Animation_alloc();
    if (animation) self->animations.items[self->animations.count++] = animation;
    return animation;
}

WithBones_Sprite_Animation* WithBones_Sprite_AnimationController_newAnimation(WithBones_Sprite_AnimationController* self, const char* animationName) {
    WithBones_Sprite_Animation* animation = appendAnimation(self);
    if (!animation) return NULL;
    WithBones_Sprite_Animation_setName(animation, animationName);
    return animation;
}

int WithBones_Sprite_AnimationController_getAnimationIndex(WithBones_Sprite_AnimationController* self, const char* animationName) {
    if (!animationName) return -1;
    for (int i=0; i<self->animations.count; i++) {
        WithBones_Sprite_Animation* animation = self->animations.items[i];
        if (strcmp(WithBones_Sprite_Animation_getName(animation), animationName) == 0) {
            return i;
        }
    }
    return -1;
}

WithBones_Sprite_Animation* WithBones_Sprite_AnimationController_getAnimation(WithBones_Sprite_AnimationController* self, const char* animationName) {
    int animationIndex = WithBones_Sprite_AnimationController_getAnimationIndex(self, animationName);
    if (animationIndex < 0) return NULL;
    return self->animations.items[animationIndex];
}

int WithBones_Sprite_AnimationController_animationCount(WithBones_Sprite_AnimationController* self) {
    return self->animations.count;
}

int WithBones_Sprite_AnimationController_selectionCount(WithBones_Sprite_AnimationController* self) {
    return self->selections.count;
}


static int selectionIndex(WithBones_Sprite_AnimationController* self, int animationIndex) {
    for (int i = 0; i < self->selections.count; i++) {
        WithBones_Sprite_AnimationController_Selection* selection = &self->selections.items[i];
        if (selection->index == animationIndex) return i;
    }
    return -1;
}

void WithBones_Sprite_AnimationController_addSelection(WithBones_Sprite_AnimationController* self, const char* animationName, float startTime) {
    int animationIndex = WithBones_Sprite_AnimationController_getAnimationIndex(self, animationName);
    if (animationIndex < 0 || selectionIndex(self, animationIndex) >= 0) return;

    if (!Selections_reserveOne(&self->selections)) return;
    self->selections.items[self->selections.count++] =
        (WithBones_Sprite_AnimationController_Selection){animationIndex, startTime};
}

void WithBones_Sprite_AnimationController_removeSelection(WithBones_Sprite_AnimationController* self, const char* animationName) {
    int animationIndex = WithBones_Sprite_AnimationController_getAnimationIndex(self, animationName);
    if (animationIndex < 0) return;

    int index = selectionIndex(self, animationIndex);
    if (index < 0) return;
    self->selections.count--;
    memmove(&self->selections.items[index], &self->selections.items[index + 1],
            (self->selections.count - index) * sizeof(*self->selections.items));
}

void WithBones_Sprite_AnimationController_resetSelection(WithBones_Sprite_AnimationController* self, const char* animationName) {
    self->selections.count = 0;
    WithBones_Sprite_AnimationController_addSelection(self, animationName, 0.0f);
}

void WithBones_Sprite_AnimationController_updateCurrentFrame(WithBones_Sprite_AnimationController* self, WithBones_Sprite_Animation_Frame currentFrame[WithBones_Animation_Keyframe_Type_Size], float currentTime) {
    //first, reset the frames
    for (int i=0; i<WithBones_Animation_Keyframe_Type_Size; i++) {
        WithBones_Sprite_Animation_Frame_reset(&currentFrame[i]);
        if (i==WithBones_Animation_Keyframe_Type_Scale || i==WithBones_Animation_Keyframe_Type_Colour || i==WithBones_Animation_Keyframe_Type_Alpha) {
            currentFrame[i].x = 1.0f;
            currentFrame[i].y = 1.0f;
            currentFrame[i].z = 1.0f;
        }
    }

    for (int i=0; i<self->selections.count; i++) {
        WithBones_Sprite_AnimationController_Selection* selection = &self->selections.items[i];
        WithBones_Sprite_Animation* animation = self->animations.items[selection->index];
        if (animation != NULL) {
            WithBones_Sprite_Animation_Frame currentAnimationFrame[WithBones_Animation_Keyframe_Type_Size];
            WithBones_Sprite_Animation_updateCurrentFrame(animation, currentAnimationFrame, currentTime+selection->startOffset);
            for (int i=0; i<WithBones_Animation_Keyframe_Type_Size; i++) {
                if (i==WithBones_Animation_Keyframe_Type_Scale || i==WithBones_Animation_Keyframe_Type_Colour || i==WithBones_Animation_Keyframe_Type_Alpha)
                    WithBones_Sprite_Animation_Frame_scaleFrame(&currentFrame[i], &currentAnimationFrame[i]);
                else
                    WithBones_Sprite_Animation_Frame_addFrame(&currentFrame[i], &currentAnimationFrame[i]);
            }
        }
    }
}

bool WithBones_Sprite_AnimationController_toJSON(WithBones_Sprite_AnimationController* self, yyjson_mut_doc* doc, yyjson_mut_val* object) {
    yyjson_mut_val* animations = yyjson_mut_obj_add_arr(doc, object, "animations");
    for (int i=0; i<self->animations.count; i++) {
        yyjson_mut_val* animation = yyjson_mut_arr_add_obj(doc, animations);
        if (!animation || !WithBones_Sprite_Animation_toJSON(self->animations.items[i], doc, animation)) return false;
    }
    return animations != NULL;
}

WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_fromJSON(WithBones_Sprite_AnimationController* self, yyjson_val* object) {
    WithBones_Sprite_AnimationController_reset(self);
    size_t i, count;
    yyjson_val* data;
    yyjson_arr_foreach(yyjson_obj_get(object, "animations"), i, count, data) {
        WithBones_Sprite_Animation* animation = appendAnimation(self);
        if (!animation || !WithBones_Sprite_Animation_fromJSON(animation, data)) return NULL;
    }

    return self;
}
