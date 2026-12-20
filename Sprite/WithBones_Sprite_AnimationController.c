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
#include "R_ObjectArray.h"

typedef struct {
    int index;
    float startOffset;
 } WithBones_Sprite_AnimationController_Selection;

struct WithBones_Sprite_AnimationController {
    R_ObjectArray* animationSelections; //WithBones_Sprite_AnimationController_Selection*
    R_ObjectArray* animations; //WithBones_Sprite_Animation*
};

int WithBones_Sprite_AnimationController_getAnimationIndex(WithBones_Sprite_AnimationController* self, const char* animationName);



WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_alloc(void) {
    WithBones_Sprite_AnimationController* self = (WithBones_Sprite_AnimationController*)calloc(1,sizeof(WithBones_Sprite_AnimationController));
    self->animationSelections = R_ObjectArray_alloc();
    self->animations = R_ObjectArray_alloc();
    WithBones_Sprite_AnimationController_resetSelection(self, 0);
    return self;
}
WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_reset(WithBones_Sprite_AnimationController* self) {
    R_ObjectArray_removeManagedAll(self->animations, (R_ObjectArray_Deallocator)WithBones_Sprite_Animation_free);
    R_ObjectArray_reset(self->animations);
    R_ObjectArray_removeAll(self->animationSelections);
    R_ObjectArray_reset(self->animationSelections);
    WithBones_Sprite_AnimationController_resetSelection(self, 0);
    return self;
}
WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_free(WithBones_Sprite_AnimationController* self) {
    R_ObjectArray_removeManagedAll(self->animations, (R_ObjectArray_Deallocator)WithBones_Sprite_Animation_free);
    R_ObjectArray_free(self->animations);
    R_ObjectArray_free(self->animationSelections);

    free(self);
    return NULL;
}

WithBones_Sprite_Animation* WithBones_Sprite_AnimationController_newAnimation(WithBones_Sprite_AnimationController* self, const char* animationName) {
    WithBones_Sprite_Animation* animation = (WithBones_Sprite_Animation*)R_ObjectArray_addManagedPointer(self->animations, (R_ObjectArray_Allocator)WithBones_Sprite_Animation_alloc);
    WithBones_Sprite_Animation_setName(animation, animationName);
    return animation;
}

int WithBones_Sprite_AnimationController_getAnimationIndex(WithBones_Sprite_AnimationController* self, const char* animationName) {
    if (!animationName) return -1;
    for (int i=0; i<R_ObjectArray_length(self->animations); i++) {
        WithBones_Sprite_Animation* animation = (WithBones_Sprite_Animation*)R_ObjectArray_pointerAtIndex(self->animations, i);
        if (strcmp(WithBones_Sprite_Animation_getName(animation), animationName) == 0) {
            return i;
        }
    }
    return -1;
}

WithBones_Sprite_Animation* WithBones_Sprite_AnimationController_getAnimation(WithBones_Sprite_AnimationController* self, const char* animationName) {
    int animationIndex = WithBones_Sprite_AnimationController_getAnimationIndex(self, animationName);
    if (animationIndex < 0) return NULL;
    return (WithBones_Sprite_Animation*)R_ObjectArray_pointerAtIndex(self->animations, animationIndex);
}

int WithBones_Sprite_AnimationController_animationCount(WithBones_Sprite_AnimationController* self) {
    return R_ObjectArray_length(self->animations);
}

int WithBones_Sprite_AnimationController_selectionCount(WithBones_Sprite_AnimationController* self) {
    return R_ObjectArray_length(self->animationSelections);
}


static int selectionIndex(WithBones_Sprite_AnimationController* self, int animationIndex) {
    for (int i = 0; i < R_ObjectArray_length(self->animationSelections); i++) {
        WithBones_Sprite_AnimationController_Selection* selection = R_ObjectArray_pointerAtIndex(self->animationSelections, i);
        if (selection->index == animationIndex) return i;
    }
    return -1;
}

void WithBones_Sprite_AnimationController_addSelection(WithBones_Sprite_AnimationController* self, const char* animationName, float startTime) {
    int animationIndex = WithBones_Sprite_AnimationController_getAnimationIndex(self, animationName);
    if (animationIndex < 0 || selectionIndex(self, animationIndex) >= 0) return;

    WithBones_Sprite_AnimationController_Selection* newSelection = R_ObjectArray_addPointer(self->animationSelections, sizeof(WithBones_Sprite_AnimationController_Selection));
    newSelection->index = animationIndex;
    newSelection->startOffset = startTime;
}
void WithBones_Sprite_AnimationController_removeSelection(WithBones_Sprite_AnimationController* self, const char* animationName) {
    int animationIndex = WithBones_Sprite_AnimationController_getAnimationIndex(self, animationName);
    if (animationIndex < 0) return;

    int index = selectionIndex(self, animationIndex);
    if (index >= 0) R_ObjectArray_removeIndex(self->animationSelections, index);
}

void WithBones_Sprite_AnimationController_resetSelection(WithBones_Sprite_AnimationController* self, const char* animationName) {
    R_ObjectArray_removeAll(self->animationSelections);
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

    for (int i=0; i<R_ObjectArray_length(self->animationSelections); i++) {
        WithBones_Sprite_AnimationController_Selection* selection = (WithBones_Sprite_AnimationController_Selection*)R_ObjectArray_pointerAtIndex(self->animationSelections, i);
        WithBones_Sprite_Animation* animation = (WithBones_Sprite_Animation*)R_ObjectArray_pointerAtIndex(self->animations, selection->index);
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

R_Dictionary* WithBones_Sprite_AnimationController_toWhit(WithBones_Sprite_AnimationController* self, R_Dictionary* whit) {
    whit = R_Dictionary_reset(whit);
    for (int i=0; i<R_ObjectArray_length(self->animations); i++) {
        WithBones_Sprite_Animation* animation = R_ObjectArray_pointerAtIndex(self->animations, i);
        R_Dictionary* animationWhit = R_Dictionary_addToArray(whit, "animations");
        if (WithBones_Sprite_Animation_toWhit(animation, animationWhit) == NULL) return NULL;
    }
    return whit;
}

WithBones_Sprite_AnimationController* WithBones_Sprite_AnimationController_fromWhit(WithBones_Sprite_AnimationController* self, R_Dictionary* whit) {
    WithBones_Sprite_AnimationController_reset(self);
    for (int i=0; i<R_Dictionary_getArraySize(whit, "animations"); i++) {
        WithBones_Sprite_Animation* animation = (WithBones_Sprite_Animation*)R_ObjectArray_addManagedPointer(self->animations, (R_ObjectArray_Allocator)WithBones_Sprite_Animation_alloc);
        if (WithBones_Sprite_Animation_fromWhit(animation, R_Dictionary_getArrayIndex(whit, "animations", i)) == NULL) return NULL;
    }

    return self;
}
