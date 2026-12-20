#ifndef WithBones_Sprite_Layer_internal_h
#define WithBones_Sprite_Layer_internal_h

#include "WithBones_Sprite_Layer.h"

void WithBones_Sprite_Layer_internalSetTime(WithBones_Sprite_Layer* self, float time, WithBones_2DGL_Matrix parent);

// Append a draw pass and find the next occupied order across all roots.
void WithBones_Sprite_Layer_renderPass(WithBones_Sprite_Layer* self,
    WithBones_Sprite_Mesh* mesh, WithBones_2DGL_Matrix parent, int order, int* next);

WithBones_Sprite_Layer* WithBones_Sprite_Layer_childAt(WithBones_Sprite_Layer* self, int index);

#endif
