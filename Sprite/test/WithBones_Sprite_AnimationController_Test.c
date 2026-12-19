#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "WithBones_Sprite_AnimationController.h"


int main(void) {
	WithBones_Sprite_AnimationController* animationController = NULL;
	animationController = WithBones_Sprite_AnimationController_alloc();
	animationController = WithBones_Sprite_AnimationController_free(animationController);
	assert(animationController == NULL);

	animationController = WithBones_Sprite_AnimationController_free(WithBones_Sprite_AnimationController_reset(WithBones_Sprite_AnimationController_alloc()));
	assert(animationController == NULL);

	animationController = WithBones_Sprite_AnimationController_alloc();
	assert(WithBones_Sprite_AnimationController_animationCount(animationController) == 0);
	WithBones_Sprite_Animation* animation = WithBones_Sprite_AnimationController_newAnimation(animationController, "Animation 0");
	assert(WithBones_Sprite_AnimationController_animationCount(animationController) == 1);
	WithBones_Sprite_Animation_Keyframe* keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f);
	keyframe->x = 1.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 2.0f);
	keyframe->x = 2.0f;
	animation = WithBones_Sprite_AnimationController_newAnimation(animationController, "Animation 1");
	assert(WithBones_Sprite_AnimationController_animationCount(animationController) == 2);
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f);
	keyframe->x = 2.0f;
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 2.0f);
	keyframe->x = 3.0f;

	assert(WithBones_Sprite_AnimationController_selectionCount(animationController) == 0);
	WithBones_Sprite_AnimationController_resetSelection(animationController, "Animation 0");
	assert(WithBones_Sprite_AnimationController_selectionCount(animationController) == 1);
	WithBones_Sprite_AnimationController_addSelection(animationController,"Animation 1",0.0f);
	assert(WithBones_Sprite_AnimationController_selectionCount(animationController) == 2);
	WithBones_Sprite_AnimationController_addSelection(animationController,"Animation 1",0.0f);
	assert(WithBones_Sprite_AnimationController_selectionCount(animationController) == 3);
	WithBones_Sprite_AnimationController_resetSelection(animationController, "Animation 0");
	assert(WithBones_Sprite_AnimationController_selectionCount(animationController) == 1);

	WithBones_Sprite_Animation_Frame currentFrame[WithBones_Animation_Keyframe_Type_Size];
	WithBones_Sprite_AnimationController_resetSelection(animationController, "Animation 0");
	WithBones_Sprite_AnimationController_addSelection(animationController,"Animation 1", 0.0f);
	WithBones_Sprite_AnimationController_updateCurrentFrame(animationController, currentFrame, 0.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Translation].x == 3.0f);
	WithBones_Sprite_AnimationController_updateCurrentFrame(animationController, currentFrame, 1.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Translation].x == 4.0f);

	WithBones_Sprite_AnimationController_resetSelection(animationController, "Animation 0");
	WithBones_Sprite_AnimationController_addSelection(animationController,"Animation 1", 1.0f);
	WithBones_Sprite_AnimationController_updateCurrentFrame(animationController, currentFrame, 0.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Translation].x == 3.5f);
	WithBones_Sprite_AnimationController_updateCurrentFrame(animationController, currentFrame, 1.0f);
	assert(currentFrame[WithBones_Animation_Keyframe_Type_Translation].x == 4.5f);

	R_Dictionary* whit = R_Dictionary_alloc();
	assert(WithBones_Sprite_AnimationController_toWhit(animationController, whit) != NULL);
	WithBones_Sprite_AnimationController* animationController2 = WithBones_Sprite_AnimationController_alloc();
	assert(WithBones_Sprite_AnimationController_fromWhit(animationController2, whit) != NULL);
	assert(WithBones_Sprite_AnimationController_getAnimation(animationController2, "Animation 0") != NULL);
	assert(WithBones_Sprite_AnimationController_getAnimation(animationController2, "Animation 1") != NULL);
	assert(WithBones_Sprite_AnimationController_getAnimation(animationController2, "New Animation 1") == NULL);
	animation = WithBones_Sprite_AnimationController_getAnimation(animationController2, "Animation 0");
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f) != NULL);
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f)->x == 1.0f);
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 2.0f) != NULL);
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 2.0f)->x == 2.0f);
	animation = WithBones_Sprite_AnimationController_getAnimation(animationController2, "Animation 1");
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f) != NULL);
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 0.0f)->x == 2.0f);
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 2.0f) != NULL);
	assert(WithBones_Sprite_Animation_closestKeyframe(animation, WithBones_Animation_Keyframe_Type_Translation, 2.0f)->x == 3.0f);



	animationController = WithBones_Sprite_AnimationController_reset(animationController);
	assert(WithBones_Sprite_AnimationController_animationCount(animationController) == 0);
	animation = WithBones_Sprite_AnimationController_newAnimation(animationController, "Epic Animation");
	assert(WithBones_Sprite_AnimationController_getAnimation(animationController, "Epic Animation") == animation);
	assert(WithBones_Sprite_AnimationController_animationCount(animationController) == 1);
	animation = WithBones_Sprite_AnimationController_newAnimation(animationController, "Super Epic Animation");
	assert(WithBones_Sprite_AnimationController_animationCount(animationController) == 2);
	assert(WithBones_Sprite_AnimationController_getAnimation(animationController, "Super Epic Animation") == animation);

	assert(WithBones_Sprite_AnimationController_getAnimation(animationController, "Epic Animation") != NULL);
	assert(WithBones_Sprite_AnimationController_getAnimation(animationController, "New Animation 1") == NULL);

	assert(strcmp(WithBones_Sprite_Animation_getName(WithBones_Sprite_AnimationController_getAnimation(animationController, "Super Epic Animation")), "Super Epic Animation") == 0);





	printf("Pass\n");
}
