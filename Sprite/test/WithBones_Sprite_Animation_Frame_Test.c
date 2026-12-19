#include <stdio.h>
#include <assert.h>
#include "WithBones_Sprite_Animation_Frame.h"


int main(void) {
	WithBones_Sprite_Animation_Frame* frame = NULL;
	frame = WithBones_Sprite_Animation_Frame_alloc();
	frame = WithBones_Sprite_Animation_Frame_free(frame);
	assert(frame == NULL);

	frame = WithBones_Sprite_Animation_Frame_free(WithBones_Sprite_Animation_Frame_reset(WithBones_Sprite_Animation_Frame_alloc()));
	assert(frame==NULL);

	frame = WithBones_Sprite_Animation_Frame_alloc();
	frame->x = 1.0f;
	WithBones_Sprite_Animation_Frame* frame2 = WithBones_Sprite_Animation_Frame_alloc();
	frame2->x = 1.0f;
	WithBones_Sprite_Animation_Frame_addFrame(frame, frame2);
	assert(frame->x == 2.0f);

	frame = WithBones_Sprite_Animation_Frame_free(frame);
	frame2 = WithBones_Sprite_Animation_Frame_free(frame2);

	printf("Pass\n");
}
