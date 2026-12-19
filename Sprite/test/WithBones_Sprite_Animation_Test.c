#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "WithBones_Sprite_Animation.h"


int main(void) {
	//printf("Alloc Test 1\n");
	WithBones_Sprite_Animation* animation = NULL;
	animation = WithBones_Sprite_Animation_alloc();
	animation = WithBones_Sprite_Animation_free(animation);
	assert(animation == NULL);

	//printf("Alloc Test 2\n");
	animation = WithBones_Sprite_Animation_free(WithBones_Sprite_Animation_reset(WithBones_Sprite_Animation_alloc()));
	assert(animation==NULL);

	//printf("Keyframe Add Tests\n");
	animation = WithBones_Sprite_Animation_alloc();
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == 0);
	WithBones_Sprite_Animation_Keyframe* keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f);
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == 1);
	assert(keyframe->time == 0.0f);
	keyframe->x = 1.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 2.0f);
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == 2);
	assert(keyframe->time == 2.0f);
	keyframe->x = 2.0f;

	//printf("Get Closest Test\n");
	keyframe = WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.5f);
	assert(keyframe->x == 1.0f);
	keyframe = WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 1.5f);
	assert(keyframe->x == 2.0f);

	//printf("Reset Test\n");
	animation = WithBones_Sprite_Animation_reset(animation);
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == 0);

	//printf("Single Frame Test\n");
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f);
	keyframe->x = 0.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 2.0f);
	keyframe->x = 1.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Rotation, 0.0f);
	keyframe->x = 10.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Rotation, 2.0f);
	keyframe->x = 11.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_RotationCentre, 0.0f);
	keyframe->x = 20.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_RotationCentre, 2.0f);
	keyframe->x = 21.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Scale, 0.0f);
	keyframe->x = 30.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Scale, 2.0f);
	keyframe->x = 31.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Colour, 0.0f);
	keyframe->x = 40.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Colour, 2.0f);
	keyframe->x = 41.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Alpha, 0.0f);
	keyframe->x = 50.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Alpha, 2.0f);
	keyframe->x = 51.0f;
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == 12);

	WithBones_Sprite_Animation_Frame currentFrame[WithBones_Animation_Keyframe_Type_Size];
	WithBones_Sprite_Animation_updateCurrentFrame(animation, currentFrame, 1.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Translation].x == 0.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Rotation].x == 10.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_RotationCentre].x == 20.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Scale].x == 30.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Colour].x == 40.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Alpha].x == 50.5f);

	WithBones_Sprite_Animation_updateCurrentFrame(animation, currentFrame, 0.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Translation].x == 0.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Rotation].x == 10.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_RotationCentre].x == 20.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Scale].x == 30.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Colour].x == 40.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Alpha].x == 50.0f);

	WithBones_Sprite_Animation_updateCurrentFrame(animation, currentFrame, 2.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Translation].x == 1.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Rotation].x == 11.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_RotationCentre].x == 21.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Scale].x == 31.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Colour].x == 41.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Alpha].x == 51.0f);

	WithBones_Sprite_Animation_updateCurrentFrame(animation, currentFrame, 3.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Translation].x == 1.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Rotation].x == 11.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_RotationCentre].x == 21.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Scale].x == 31.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Colour].x == 41.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Alpha].x == 51.0f);

	WithBones_Sprite_Animation_setLooping(animation, NO);
	assert(WithBones_Sprite_Animation_getLooping(animation) == NO);
	WithBones_Sprite_Animation_setLooping(animation, YES);
	assert(WithBones_Sprite_Animation_getLooping(animation) == YES);
	WithBones_Sprite_Animation_updateCurrentFrame(animation, currentFrame, 3.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Translation].x == 0.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Rotation].x == 10.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_RotationCentre].x == 20.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Scale].x == 30.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Colour].x == 40.5f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Alpha].x == 50.5f);

	WithBones_Sprite_Animation_setLength(animation, 23.54f);
	assert(WithBones_Sprite_Animation_getLength(animation) == 23.54f);
	WithBones_Sprite_Animation_setLength(animation, 2.0f);
	assert(WithBones_Sprite_Animation_getLength(animation) == 2.0f);


	//printf("Keyframe Remove Tests\n");
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == 12);
	WithBones_Sprite_Animation_deleteKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 2.0f);
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == 11);
	keyframe = WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 1.5f);
	assert(keyframe->time == 0.0f);
	WithBones_Sprite_Animation_deleteKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f);
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == 10);
	WithBones_Sprite_Animation_deleteKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f);
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == 10);

	//naming tests
	char name1[] = "Name 1";
	char name2[] = "The Second Name";
	assert(strcmp(WithBones_Sprite_Animation_getName(animation), "Unnamed Animation") == 0);
	WithBones_Sprite_Animation_setName(animation, name1);
	assert(strcmp(WithBones_Sprite_Animation_getName(animation), name1) == 0);
	WithBones_Sprite_Animation_setName(animation, name2);
	assert(strcmp(WithBones_Sprite_Animation_getName(animation), name2) == 0);

	R_Dictionary* whit = R_Dictionary_alloc();
	assert(WithBones_Sprite_Animation_toWhit(animation, whit) != NULL);
	WithBones_Sprite_Animation* animation2 = WithBones_Sprite_Animation_alloc();
	assert(WithBones_Sprite_Animation_fromWhit(animation2, whit) != NULL);
	assert(strcmp(WithBones_Sprite_Animation_getName(animation), WithBones_Sprite_Animation_getName(animation2)) == 0);
	assert(WithBones_Sprite_Animation_getLooping(animation) == WithBones_Sprite_Animation_getLooping(animation2));
	assert(WithBones_Sprite_Animation_getLength(animation) == WithBones_Sprite_Animation_getLength(animation2));
	assert(WithBones_Sprite_Animation_keyframeCount(animation) == WithBones_Sprite_Animation_keyframeCount(animation2));
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Scale, 0.0f)->x == 30.0f);
	assert(WithBones_Sprite_Animation_closestKeyframe(animation2, WithBones_Animation_Keyframe_Type_Scale, 0.0f)->x == 30.0f);
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Rotation, 2.0f)->x == 11.0f);
	assert(WithBones_Sprite_Animation_closestKeyframe(animation2, WithBones_Animation_Keyframe_Type_Rotation, 2.0f)->x == 11.0f);


	animation = WithBones_Sprite_Animation_free(animation);
	animation2 = WithBones_Sprite_Animation_free(animation2);
	whit = R_Dictionary_free(whit);

	printf("Pass\n");
}
