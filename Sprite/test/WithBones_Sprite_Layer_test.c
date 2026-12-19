#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include "WithBones_Sprite_Layer.h"

//super-secret internal function!
float* WithBones_Sprite_Mesh_getVertexBuffer(WithBones_Sprite_Mesh* self);


int main(void) {
	WithBones_Sprite_Layer* layer = WithBones_Sprite_Layer_alloc();
	layer = WithBones_Sprite_Layer_reset(layer);
	layer = WithBones_Sprite_Layer_free(layer);

	//test naming and search
	layer = WithBones_Sprite_Layer_alloc();
	WithBones_Sprite_Layer_setName(layer, "top");
	WithBones_Sprite_Layer* foundLayer = WithBones_Sprite_Layer_findLayerWithName(layer, "top");
	assert(layer == foundLayer);

	//test children
	WithBones_Sprite_Layer* childBob = WithBones_Sprite_Layer_newChild(layer);
	WithBones_Sprite_Layer_setName(childBob, "bob");
	WithBones_Sprite_Layer* childBilly = WithBones_Sprite_Layer_newChild(layer);
	WithBones_Sprite_Layer_setName(childBilly, "billy");
	WithBones_Sprite_Layer* childJoe = WithBones_Sprite_Layer_newChild(layer);
	WithBones_Sprite_Layer_setName(childJoe, "joe");
	assert(childBob == WithBones_Sprite_Layer_findLayerWithName(layer, "bob"));
	assert(childBilly == WithBones_Sprite_Layer_findLayerWithName(layer, "billy"));
	assert(childJoe == WithBones_Sprite_Layer_findLayerWithName(layer, "joe"));

	//test grandchildren
	WithBones_Sprite_Layer* childBobSecond = WithBones_Sprite_Layer_newChild(childBob);
	WithBones_Sprite_Layer_setName(childBobSecond, "bob second");
	assert(childBobSecond == WithBones_Sprite_Layer_findLayerWithName(layer, "bob second"));

	//clean up everything
	layer = WithBones_Sprite_Layer_free(layer);
	layer = WithBones_Sprite_Layer_alloc();
	WithBones_Sprite_Layer_setName(layer, "parent0");

	//set vertices
	WithBones_Sprite_Layer_setVertex(layer, 0, 0.0f, 0.0f, WithBones_Sprite_Layer_FollowMode_Independent);
	WithBones_Sprite_Layer_setVertex(layer, 1, 1.0f, 0.0f, WithBones_Sprite_Layer_FollowMode_Independent);
	WithBones_Sprite_Layer_setVertex(layer, 2, 0.0f, 1.0f, WithBones_Sprite_Layer_FollowMode_Independent);
	WithBones_Sprite_Layer_setVertex(layer, 3, 1.0f, 1.0f, WithBones_Sprite_Layer_FollowMode_Independent);
	//WithBones_Sprite_Layer_setTime(layer, 0.0f);
	WithBones_Sprite_Mesh* mesh = WithBones_Sprite_Mesh_alloc();
	WithBones_Sprite_Layer_renderToMesh(layer, mesh);
	float* vertexOut = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
	assert(vertexOut[0]  == 0.0f); assert(vertexOut[1]  == 0.0f); assert(vertexOut[2]  == 0.0f);
	assert(vertexOut[3]  == 1.0f); assert(vertexOut[4]  == 0.0f); assert(vertexOut[5]  == 0.0f);
	assert(vertexOut[6]  == 1.0f); assert(vertexOut[7]  == 1.0f); assert(vertexOut[8]  == 0.0f);
	assert(vertexOut[9]  == 0.0f); assert(vertexOut[10] == 0.0f); assert(vertexOut[11] == 0.0f);
	assert(vertexOut[12] == 1.0f); assert(vertexOut[13] == 1.0f); assert(vertexOut[14] == 0.0f);
	assert(vertexOut[15] == 0.0f); assert(vertexOut[16] == 1.0f); assert(vertexOut[17] == 0.0f);

	//test rendering vretices
	float actualTestDataRGBA[2*2*4];
	WithBones_Sprite_Mesh_renderToData(mesh, actualTestDataRGBA, WithBones_Size_Make(2.0f, 2.0f), NULL);
	float actualTestDataBW[2*2];
	for (int i=0; i<(2*2); i++) actualTestDataBW[i] = actualTestDataRGBA[i*4+3]*(actualTestDataRGBA[i*4+0] + actualTestDataRGBA[i*4+1] + actualTestDataRGBA[i*4+2])/3.0f;
	assert(actualTestDataBW[0] == 1.0f);
	assert(actualTestDataBW[1] == 1.0f);
	assert(actualTestDataBW[2] == 1.0f);
	assert(actualTestDataBW[3] == 1.0f);

	//drawing with a child
	WithBones_Sprite_Layer_setName(layer, "parent1");
	WithBones_Sprite_Layer* child = WithBones_Sprite_Layer_newChild(layer);
	WithBones_Sprite_Layer_setName(child, "child");
	WithBones_Sprite_Layer_setVertex(child, 0, 0.5f, 0.5f, WithBones_Sprite_Layer_FollowMode_Independent);
	WithBones_Sprite_Layer_setVertex(child, 1, 1.0f, 0.5f, WithBones_Sprite_Layer_FollowMode_Independent);
	WithBones_Sprite_Layer_setVertex(child, 2, 0.5f, 1.0f, WithBones_Sprite_Layer_FollowMode_Independent);
	WithBones_Sprite_Layer_setVertex(child, 3, 1.0f, 1.0f, WithBones_Sprite_Layer_FollowMode_Independent);
	WithBones_Sprite_Layer_renderToMesh(layer, mesh);
	vertexOut = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
	assert(vertexOut[0]  == 0.0f); assert(vertexOut[1]  == 0.0f); assert(vertexOut[2]  == 0.0f);
	assert(vertexOut[3]  == 1.0f); assert(vertexOut[4]  == 0.0f); assert(vertexOut[5]  == 0.0f);
	assert(vertexOut[6]  == 1.0f); assert(vertexOut[7]  == 1.0f); assert(vertexOut[8]  == 0.0f);
	assert(vertexOut[9]  == 0.0f); assert(vertexOut[10] == 0.0f); assert(vertexOut[11] == 0.0f);
	assert(vertexOut[12] == 1.0f); assert(vertexOut[13] == 1.0f); assert(vertexOut[14] == 0.0f);
	assert(vertexOut[15] == 0.0f); assert(vertexOut[16] == 1.0f); assert(vertexOut[17] == 0.0f);

	assert(vertexOut[18] == 0.5f); assert(vertexOut[19] == 0.5f); assert(vertexOut[20] == 0.0f);
	assert(vertexOut[21] == 1.0f); assert(vertexOut[22] == 0.5f); assert(vertexOut[23] == 0.0f);
	assert(vertexOut[24] == 1.0f); assert(vertexOut[25] == 1.0f); assert(vertexOut[26] == 0.0f);
	assert(vertexOut[27] == 0.5f); assert(vertexOut[28] == 0.5f); assert(vertexOut[29] == 0.0f);
	assert(vertexOut[30] == 1.0f); assert(vertexOut[31] == 1.0f); assert(vertexOut[32] == 0.0f);
	assert(vertexOut[33] == 0.5f); assert(vertexOut[34] == 1.0f); assert(vertexOut[35] == 0.0f);

	//parent animation applies to children
	WithBones_Sprite_Animation* animation = WithBones_Sprite_Layer_newAnimation(layer, "Scale Test");
	WithBones_Sprite_Animation_Keyframe* keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Scale, 0.0f);
	keyframe->x = 2.0f;
	keyframe->y = 2.0f;
	WithBones_Sprite_Layer_resetAnimationSelection(layer, "Scale Test");
	WithBones_Sprite_Layer_setTime(layer, 0.0f);
	WithBones_Sprite_Layer_renderToMesh(layer, mesh);
	vertexOut = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
	assert(vertexOut[0]  == 0.0f); assert(vertexOut[1]  == 0.0f); assert(vertexOut[2]  == 0.0f);
	assert(vertexOut[3]  == 2.0f); assert(vertexOut[4]  == 0.0f); assert(vertexOut[5]  == 0.0f);
	assert(vertexOut[6]  == 2.0f); assert(vertexOut[7]  == 2.0f); assert(vertexOut[8]  == 0.0f);
	assert(vertexOut[9]  == 0.0f); assert(vertexOut[10] == 0.0f); assert(vertexOut[11] == 0.0f);
	assert(vertexOut[12] == 2.0f); assert(vertexOut[13] == 2.0f); assert(vertexOut[14] == 0.0f);
	assert(vertexOut[15] == 0.0f); assert(vertexOut[16] == 2.0f); assert(vertexOut[17] == 0.0f);

	assert(vertexOut[18] == 1.0f); assert(vertexOut[19] == 1.0f); assert(vertexOut[20] == 0.0f);
	assert(vertexOut[21] == 2.0f); assert(vertexOut[22] == 1.0f); assert(vertexOut[23] == 0.0f);
	assert(vertexOut[24] == 2.0f); assert(vertexOut[25] == 2.0f); assert(vertexOut[26] == 0.0f);
	assert(vertexOut[27] == 1.0f); assert(vertexOut[28] == 1.0f); assert(vertexOut[29] == 0.0f);
	assert(vertexOut[30] == 2.0f); assert(vertexOut[31] == 2.0f); assert(vertexOut[32] == 0.0f);
	assert(vertexOut[33] == 1.0f); assert(vertexOut[34] == 2.0f); assert(vertexOut[35] == 0.0f);

	//children animations apply on top of parents
	animation = WithBones_Sprite_Layer_newAnimation(layer, "Scale Test 2");
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Scale, 0.0f);
	keyframe->x = 2.0f;
	keyframe->y = 2.0f;
	animation = WithBones_Sprite_Layer_newAnimation(child, "Scale Test 2");
	keyframe = WithBones_Sprite_Animation_newKeyframe(animation, WithBones_Animation_Keyframe_Type_Scale, 0.0f);
	keyframe->x = 0.1f;
	keyframe->y = 0.1f;
	WithBones_Sprite_Layer_resetAnimationSelection(layer, "Scale Test 2");
	WithBones_Sprite_Layer_setTime(layer, 0.0f);
	WithBones_Sprite_Layer_renderToMesh(layer, mesh);
	vertexOut = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
	assert(vertexOut[0]  == 0.0f); assert(vertexOut[1]  == 0.0f); assert(vertexOut[2]  == 0.0f);
	assert(vertexOut[3]  == 2.0f); assert(vertexOut[4]  == 0.0f); assert(vertexOut[5]  == 0.0f);
	assert(vertexOut[6]  == 2.0f); assert(vertexOut[7]  == 2.0f); assert(vertexOut[8]  == 0.0f);
	assert(vertexOut[9]  == 0.0f); assert(vertexOut[10] == 0.0f); assert(vertexOut[11] == 0.0f);
	assert(vertexOut[12] == 2.0f); assert(vertexOut[13] == 2.0f); assert(vertexOut[14] == 0.0f);
	assert(vertexOut[15] == 0.0f); assert(vertexOut[16] == 2.0f); assert(vertexOut[17] == 0.0f);

	assert(vertexOut[18] == 0.1f); assert(vertexOut[19] == 0.1f); assert(vertexOut[20] == 0.0f);
	assert(vertexOut[21] == 0.2f); assert(vertexOut[22] == 0.1f); assert(vertexOut[23] == 0.0f);
	assert(vertexOut[24] == 0.2f); assert(vertexOut[25] == 0.2f); assert(vertexOut[26] == 0.0f);
	assert(vertexOut[27] == 0.1f); assert(vertexOut[28] == 0.1f); assert(vertexOut[29] == 0.0f);
	assert(vertexOut[30] == 0.2f); assert(vertexOut[31] == 0.2f); assert(vertexOut[32] == 0.0f);
	assert(vertexOut[33] == 0.1f); assert(vertexOut[34] == 0.2f); assert(vertexOut[35] == 0.0f);

	//animation-selection
	WithBones_Sprite_Layer_resetAnimationSelection(layer, "Scale Test");
	WithBones_Sprite_Layer_setTime(layer, 0.0f);
	WithBones_Sprite_Layer_renderToMesh(layer, mesh);
	vertexOut = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
	assert(vertexOut[0]  == 0.0f); assert(vertexOut[1]  == 0.0f); assert(vertexOut[2]  == 0.0f);
	assert(vertexOut[3]  == 2.0f); assert(vertexOut[4]  == 0.0f); assert(vertexOut[5]  == 0.0f);
	assert(vertexOut[6]  == 2.0f); assert(vertexOut[7]  == 2.0f); assert(vertexOut[8]  == 0.0f);
	assert(vertexOut[9]  == 0.0f); assert(vertexOut[10] == 0.0f); assert(vertexOut[11] == 0.0f);
	assert(vertexOut[12] == 2.0f); assert(vertexOut[13] == 2.0f); assert(vertexOut[14] == 0.0f);
	assert(vertexOut[15] == 0.0f); assert(vertexOut[16] == 2.0f); assert(vertexOut[17] == 0.0f);

	assert(vertexOut[18] == 1.0f); assert(vertexOut[19] == 1.0f); assert(vertexOut[20] == 0.0f);
	assert(vertexOut[21] == 2.0f); assert(vertexOut[22] == 1.0f); assert(vertexOut[23] == 0.0f);
	assert(vertexOut[24] == 2.0f); assert(vertexOut[25] == 2.0f); assert(vertexOut[26] == 0.0f);
	assert(vertexOut[27] == 1.0f); assert(vertexOut[28] == 1.0f); assert(vertexOut[29] == 0.0f);
	assert(vertexOut[30] == 2.0f); assert(vertexOut[31] == 2.0f); assert(vertexOut[32] == 0.0f);
	assert(vertexOut[33] == 1.0f); assert(vertexOut[34] == 2.0f); assert(vertexOut[35] == 0.0f);

	//multiple animation selections
	WithBones_Sprite_Layer_resetAnimationSelection(layer, "Scale Test");
	WithBones_Sprite_Layer_addAnimationSelection(layer, "Scale Test 2", 0.0f);
	WithBones_Sprite_Layer_setTime(layer, 0.0f);
	WithBones_Sprite_Layer_renderToMesh(layer, mesh);
	vertexOut = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
	assert(vertexOut[0]  == 0.0f); assert(vertexOut[1]  == 0.0f); assert(vertexOut[2]  == 0.0f);
	assert(vertexOut[3]  == 4.0f); assert(vertexOut[4]  == 0.0f); assert(vertexOut[5]  == 0.0f);
	assert(vertexOut[6]  == 4.0f); assert(vertexOut[7]  == 4.0f); assert(vertexOut[8]  == 0.0f);
	assert(vertexOut[9]  == 0.0f); assert(vertexOut[10] == 0.0f); assert(vertexOut[11] == 0.0f);
	assert(vertexOut[12] == 4.0f); assert(vertexOut[13] == 4.0f); assert(vertexOut[14] == 0.0f);
	assert(vertexOut[15] == 0.0f); assert(vertexOut[16] == 4.0f); assert(vertexOut[17] == 0.0f);

	assert(vertexOut[18] == 0.2f); assert(vertexOut[19] == 0.2f); assert(vertexOut[20] == 0.0f);
	assert(vertexOut[21] == 0.4f); assert(vertexOut[22] == 0.2f); assert(vertexOut[23] == 0.0f);
	assert(vertexOut[24] == 0.4f); assert(vertexOut[25] == 0.4f); assert(vertexOut[26] == 0.0f);
	assert(vertexOut[27] == 0.2f); assert(vertexOut[28] == 0.2f); assert(vertexOut[29] == 0.0f);
	assert(vertexOut[30] == 0.4f); assert(vertexOut[31] == 0.4f); assert(vertexOut[32] == 0.0f);
	assert(vertexOut[33] == 0.2f); assert(vertexOut[34] == 0.4f); assert(vertexOut[35] == 0.0f);

	WithBones_Sprite_Layer_removeAnimationSelection(layer, "Scale Test");
	WithBones_Sprite_Layer_setTime(layer, 0.0f);
	WithBones_Sprite_Layer_renderToMesh(layer, mesh);
	vertexOut = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
	assert(vertexOut[0]  == 0.0f); assert(vertexOut[1]  == 0.0f); assert(vertexOut[2]  == 0.0f);
	assert(vertexOut[3]  == 2.0f); assert(vertexOut[4]  == 0.0f); assert(vertexOut[5]  == 0.0f);
	assert(vertexOut[6]  == 2.0f); assert(vertexOut[7]  == 2.0f); assert(vertexOut[8]  == 0.0f);
	assert(vertexOut[9]  == 0.0f); assert(vertexOut[10] == 0.0f); assert(vertexOut[11] == 0.0f);
	assert(vertexOut[12] == 2.0f); assert(vertexOut[13] == 2.0f); assert(vertexOut[14] == 0.0f);
	assert(vertexOut[15] == 0.0f); assert(vertexOut[16] == 2.0f); assert(vertexOut[17] == 0.0f);

	assert(vertexOut[18] == 0.1f); assert(vertexOut[19] == 0.1f); assert(vertexOut[20] == 0.0f);
	assert(vertexOut[21] == 0.2f); assert(vertexOut[22] == 0.1f); assert(vertexOut[23] == 0.0f);
	assert(vertexOut[24] == 0.2f); assert(vertexOut[25] == 0.2f); assert(vertexOut[26] == 0.0f);
	assert(vertexOut[27] == 0.1f); assert(vertexOut[28] == 0.1f); assert(vertexOut[29] == 0.0f);
	assert(vertexOut[30] == 0.2f); assert(vertexOut[31] == 0.2f); assert(vertexOut[32] == 0.0f);
	assert(vertexOut[33] == 0.1f); assert(vertexOut[34] == 0.2f); assert(vertexOut[35] == 0.0f);

	R_Dictionary* whit = R_Dictionary_alloc();
	assert(WithBones_Sprite_Layer_toWhit(layer, whit) != NULL);
	WithBones_Sprite_Layer* layer2 = WithBones_Sprite_Layer_alloc();
	assert(WithBones_Sprite_Layer_fromWhit(layer2, whit) != NULL);

	assert(WithBones_Sprite_Layer_findLayerWithName(layer2, "parent1") == layer2);
	assert(WithBones_Sprite_Layer_findLayerWithName(layer2, "child") != NULL);
	assert(WithBones_Sprite_Layer_getAnimation(layer2, "Scale Test") != NULL);
	WithBones_Sprite_Animation_Keyframe* keyframe2 = WithBones_Sprite_Animation_closestKeyframe(WithBones_Sprite_Layer_getAnimation(layer2, "Scale Test"), WithBones_Animation_Keyframe_Type_Scale, 0.0f);
	WithBones_Sprite_Animation_Keyframe* keyframe1 = WithBones_Sprite_Animation_closestKeyframe(WithBones_Sprite_Layer_getAnimation(layer,  "Scale Test"), WithBones_Animation_Keyframe_Type_Scale, 0.0f);
	assert(keyframe1->x == keyframe2->x);
	assert(keyframe1->y == keyframe2->y);

	WithBones_Sprite_Layer_resetAnimationSelection(layer2, "Scale Test");
	WithBones_Sprite_Layer_addAnimationSelection(layer2, "Scale Test 2", 0.0f);
	WithBones_Sprite_Layer_setTime(layer2, 0.0f);
	WithBones_Sprite_Layer_renderToMesh(layer2, mesh);
	vertexOut = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
	assert(vertexOut[0]  == 0.0f); assert(vertexOut[1]  == 0.0f); assert(vertexOut[2]  == 0.0f);
	assert(vertexOut[3]  == 4.0f); assert(vertexOut[4]  == 0.0f); assert(vertexOut[5]  == 0.0f);
	assert(vertexOut[6]  == 4.0f); assert(vertexOut[7]  == 4.0f); assert(vertexOut[8]  == 0.0f);
	assert(vertexOut[9]  == 0.0f); assert(vertexOut[10] == 0.0f); assert(vertexOut[11] == 0.0f);
	assert(vertexOut[12] == 4.0f); assert(vertexOut[13] == 4.0f); assert(vertexOut[14] == 0.0f);
	assert(vertexOut[15] == 0.0f); assert(vertexOut[16] == 4.0f); assert(vertexOut[17] == 0.0f);

	assert(vertexOut[18] == 0.2f); assert(vertexOut[19] == 0.2f); assert(vertexOut[20] == 0.0f);
	assert(vertexOut[21] == 0.4f); assert(vertexOut[22] == 0.2f); assert(vertexOut[23] == 0.0f);
	assert(vertexOut[24] == 0.4f); assert(vertexOut[25] == 0.4f); assert(vertexOut[26] == 0.0f);
	assert(vertexOut[27] == 0.2f); assert(vertexOut[28] == 0.2f); assert(vertexOut[29] == 0.0f);
	assert(vertexOut[30] == 0.4f); assert(vertexOut[31] == 0.4f); assert(vertexOut[32] == 0.0f);
	assert(vertexOut[33] == 0.2f); assert(vertexOut[34] == 0.4f); assert(vertexOut[35] == 0.0f);

	layer = WithBones_Sprite_Layer_free(layer);
	mesh = WithBones_Sprite_Mesh_free(mesh);
	whit = R_Dictionary_free(whit);
	layer2 = WithBones_Sprite_Layer_free(layer2);


	printf("Pass\n");
}
