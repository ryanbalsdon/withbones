#include <stdio.h>
#include <assert.h>
#include "WithBones_Sprite_Animation_Keyframe.h"
#include <string.h>


int main(void) {
	WithBones_Sprite_Animation_Keyframe* keyframe = NULL;
	keyframe = WithBones_Sprite_Animation_Keyframe_alloc();
	keyframe = WithBones_Sprite_Animation_Keyframe_free(keyframe);
	assert(keyframe == NULL);

	keyframe = WithBones_Sprite_Animation_Keyframe_free(WithBones_Sprite_Animation_Keyframe_reset(WithBones_Sprite_Animation_Keyframe_alloc()));
	assert(keyframe == NULL);

	keyframe = WithBones_Sprite_Animation_Keyframe_alloc();
	keyframe->x = 1.0f;
	keyframe->y = 2.0f;
	keyframe->z = 0.0f;
	keyframe->time = 1.75f;
	keyframe->active = 1;
	keyframe->easeIn = 1;
	keyframe->easeOut = 0;
	keyframe->type = WithBones_Animation_Keyframe_Type_Scale;

	R_Dictionary* whit = R_Dictionary_alloc();
	assert(WithBones_Sprite_Animation_Keyframe_toWhit(keyframe, whit) != NULL);
	WithBones_Sprite_Animation_Keyframe* keyframe2 = WithBones_Sprite_Animation_Keyframe_alloc();
	assert(WithBones_Sprite_Animation_Keyframe_fromWhit(keyframe2, whit) != NULL);
	assert(memcmp(keyframe, keyframe2, sizeof(WithBones_Sprite_Animation_Keyframe)) == 0);

	keyframe = WithBones_Sprite_Animation_Keyframe_free(keyframe);
	keyframe2 = WithBones_Sprite_Animation_Keyframe_free(keyframe2);
	whit = R_Dictionary_free(whit);

	printf("Pass\n");
}
