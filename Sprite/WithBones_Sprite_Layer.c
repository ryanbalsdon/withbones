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

#include "WithBones_Sprite_Layer.h"
#include "WithBones_2DGL.h"
#include <stdlib.h>
#include "ObjCTypes.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "R_ObjectArray.h"
#include "R_String.h"
#include "WithBones_Sprite_AnimationController.h"
#include <stdbool.h>

void WithBones_Sprite_Layer_resetInternalBuffers(WithBones_Sprite_Layer* self);
int WithBones_Sprite_Layer_findLowestRenderOrder(WithBones_Sprite_Layer* self);
void WithBones_Sprite_Layer_internalRenderOrderToMesh(WithBones_Sprite_Layer* self, int renderOrder, WithBones_Sprite_Mesh* mesh, WithBones_2DGL_Matrix currentMatrix);
void WithBones_Sprite_Layer_internalRenderToMesh(WithBones_Sprite_Layer* self, WithBones_Sprite_Mesh* mesh, WithBones_2DGL_Matrix currentMatrix);
bool WithBones_Sprite_Layer_isIndependentFollowMode(WithBones_Sprite_Layer* self);
bool WithBones_Sprite_Layer_testFollowMode(WithBones_Sprite_Layer* self, WithBones_Sprite_Layer_FollowMode followMode);
WithBones_2DGL_Matrix WithBones_Sprite_Layer_getTransformMatrix(WithBones_Sprite_Layer* self);
WithBones_2DGL_Vertex WithBones_Sprite_Layer_GetCenterVertex(WithBones_2DGL_Vertex* vertices);
void WithBones_Sprite_Layer_internalSetTime(WithBones_Sprite_Layer* self, float absoluteTime, WithBones_2DGL_Matrix currentMatrix);
bool WithBones_Sprite_Layer_findNextRenderOrder(WithBones_Sprite_Layer* self, int* renderOrder);


struct WithBones_Sprite_Layer {
    R_ObjectArray* children;
	WithBones_Sprite_AnimationController* animationController;
	WithBones_Sprite_Animation_Frame currentFrame[WithBones_Animation_Keyframe_Type_Size];

	R_String* name;
	int renderOrder;

	WithBones_2DGL_Vertex vertices[4];
	WithBones_Sprite_Layer_FollowMode followMode[4];

	float currentTime;

	float compoundColour[4];
	WithBones_2DGL_Matrix currentMatrix;

	float vertexBuffer[12][3];
	float texBuffer[12][2];
	float colourBuffer[12][4];
};

WithBones_Sprite_Layer* WithBones_Sprite_Layer_alloc(void) {
	WithBones_Sprite_Layer* self = (WithBones_Sprite_Layer*)calloc(1,sizeof(WithBones_Sprite_Layer));
	self->children = R_ObjectArray_alloc();
	self->animationController = WithBones_Sprite_AnimationController_alloc();
	self->currentMatrix = WithBones_2DGL_Matrix_Identity();
	self->name = R_String_alloc();
	WithBones_Sprite_Layer_setName(self, "Unnamed Layer");

	WithBones_Sprite_Layer_resetInternalBuffers(self);


	return self;
}
WithBones_Sprite_Layer* WithBones_Sprite_Layer_reset(WithBones_Sprite_Layer* self) {
	R_ObjectArray_removeManagedAll(self->children, (R_ObjectArray_Deallocator)WithBones_Sprite_Layer_free);
	R_ObjectArray_reset(self->children);
	WithBones_Sprite_AnimationController_reset(self->animationController);
	WithBones_Sprite_Layer_setName(self, "Unnamed Layer");

	self->currentMatrix = WithBones_2DGL_Matrix_Identity();
	self->renderOrder = 0;
	self->currentTime = 0.0f;

	for (int i=0; i<4; i++) {
		self->vertices[i] = WithBones_2DGL_Vertex_XYMake(0.0f, 0.0f);
		self->followMode[i] = WithBones_Sprite_Layer_FollowMode_Independent;
	}

	WithBones_Sprite_Layer_resetInternalBuffers(self);

	return self;
}
WithBones_Sprite_Layer* WithBones_Sprite_Layer_free(WithBones_Sprite_Layer* self) {
	R_ObjectArray_removeManagedAll(self->children, (R_ObjectArray_Deallocator)WithBones_Sprite_Layer_free);
	self->children = R_ObjectArray_free(self->children);
	self->animationController = WithBones_Sprite_AnimationController_free(self->animationController);
	self->name = R_String_free(self->name);

	free(self);
	return NULL;
}


void WithBones_Sprite_Layer_setName(WithBones_Sprite_Layer* self, const char* name) {
	R_String_setString(self->name, name);
}

void WithBones_Sprite_Layer_setVertex(WithBones_Sprite_Layer* self, int vertexIndex, float x, float y, WithBones_Sprite_Layer_FollowMode followMode) {
	self->vertices[vertexIndex] = WithBones_2DGL_Vertex_XYMake(x, y);
	self->followMode[vertexIndex] = followMode;
	WithBones_Sprite_Layer_resetInternalBuffers(self);
}

void WithBones_Sprite_Layer_resetInternalBuffers(WithBones_Sprite_Layer* self) {
	bool indyPolygon = WithBones_Sprite_Layer_isIndependentFollowMode(self);

	float unTransformedVertices[5][2];
	float texVertices[5][2];
	float colours[5][4];


	for (int i=0; i<5; i++) {
		for (int j=0; j<4; j++)
		colours[i][j] = 1.0f;
	}

	for (int i=0; i<4; i++) {
		unTransformedVertices[i][0] = self->vertices[i].x;
		unTransformedVertices[i][1] = self->vertices[i].y;

		texVertices[i][0] = unTransformedVertices[i][0];
		texVertices[i][1] = 1.0f - unTransformedVertices[i][1];

	}

	if (indyPolygon == NO) {
		//untransformed weighting
		float cornerdistX = unTransformedVertices[0][0]-unTransformedVertices[3][0];
		float cornerdistY = unTransformedVertices[0][1]-unTransformedVertices[3][1];
		float corner1distMag = sqrtf(cornerdistX*cornerdistX+cornerdistY*cornerdistY);
		cornerdistX = unTransformedVertices[1][0]-unTransformedVertices[2][0];
		cornerdistY = unTransformedVertices[1][1]-unTransformedVertices[2][1];
		float corner2distMag = sqrt(cornerdistX*cornerdistX+cornerdistY*cornerdistY);
		float unTransCorner1weight = corner2distMag;
		float unTransCorner2weight = corner1distMag;
		unTransCorner1weight *= 2.0f/(corner1distMag+corner2distMag);
		unTransCorner2weight *= 2.0f/(corner1distMag+corner2distMag);

		//5th-wheel weighted average
		unTransformedVertices[4][0] = unTransCorner1weight*(unTransformedVertices[0][0] + unTransformedVertices[3][0])*0.25f +
						unTransCorner2weight*(unTransformedVertices[2][0] + unTransformedVertices[1][0])*0.25f;
		unTransformedVertices[4][1] = unTransCorner1weight*(unTransformedVertices[0][1] + unTransformedVertices[3][1])*0.25f +
						unTransCorner2weight*(unTransformedVertices[2][1] + unTransformedVertices[1][1])*0.25f;
		texVertices[4][0] = unTransCorner1weight*(unTransformedVertices[0][0] + unTransformedVertices[3][0])*0.25f +
						unTransCorner2weight*(unTransformedVertices[2][0] + unTransformedVertices[1][0])*0.25f;
		texVertices[4][1] = unTransCorner1weight*(unTransformedVertices[0][1] + unTransformedVertices[3][1])*0.25f +
						unTransCorner2weight*(unTransformedVertices[2][1] + unTransformedVertices[1][1])*0.25f;
		texVertices[4][1] = 1.0f - texVertices[4][1];

		colours[4][0] = (colours[0][0] + colours[3][0])*0.25f + (colours[2][0] + colours[1][0])*0.25f;
		colours[4][1] = (colours[0][1] + colours[3][1])*0.25f + (colours[2][1] + colours[1][1])*0.25f;
		colours[4][2] = (colours[0][2] + colours[3][2])*0.25f + (colours[2][2] + colours[1][2])*0.25f;
		colours[4][3] = (colours[0][3] + colours[3][3])*0.25f + (colours[2][3] + colours[1][3])*0.25f;

	}

	for (int currentIndex = 0; currentIndex < ((indyPolygon == NO) ? 12 : 6); currentIndex++) {
		int currentVertex;
		if (indyPolygon == NO) {
			switch (currentIndex) {
				case 0:
					currentVertex = 0; break;
				case 1:
					currentVertex = 1; break;
				case 2:
					currentVertex = 4; break;
				case 3:
					currentVertex = 1; break;
				case 4:
					currentVertex = 3; break;
				case 5:
					currentVertex = 4; break;
				case 6:
					currentVertex = 3; break;
				case 7:
					currentVertex = 2; break;
				case 8:
					currentVertex = 4; break;
				case 9:
					currentVertex = 2; break;
				case 10:
					currentVertex = 0; break;
				case 11:
					currentVertex = 4; break;
			}
		}
		else {
			switch (currentIndex) {
				case 0:
					currentVertex = 0; break;
				case 1:
					currentVertex = 1; break;
				case 2:
					currentVertex = 3; break;
				case 3:
					currentVertex = 0; break;
				case 4:
					currentVertex = 3; break;
				case 5:
					currentVertex = 2; break;
			}
		}

		self->texBuffer[currentIndex][0] = texVertices[currentVertex][0];
		self->texBuffer[currentIndex][1] = texVertices[currentVertex][1];

		self->colourBuffer[currentIndex][0] = colours[currentVertex][0];
		self->colourBuffer[currentIndex][1] = colours[currentVertex][1];
		self->colourBuffer[currentIndex][2] = colours[currentVertex][2];
		self->colourBuffer[currentIndex][3] = colours[currentVertex][3];

		self->vertexBuffer[currentIndex][0] = unTransformedVertices[currentVertex][0];
		self->vertexBuffer[currentIndex][1] = unTransformedVertices[currentVertex][1];
		self->vertexBuffer[currentIndex][2] = 0.0f;
	}
}

bool WithBones_Sprite_Layer_isIndependentFollowMode(WithBones_Sprite_Layer* self) {
	return ((WithBones_Sprite_Layer_FollowMode_Independent == self->followMode[0]) &&
			(WithBones_Sprite_Layer_FollowMode_Independent == self->followMode[1]) &&
			(WithBones_Sprite_Layer_FollowMode_Independent == self->followMode[2]) &&
			(WithBones_Sprite_Layer_FollowMode_Independent == self->followMode[3]));
}
bool WithBones_Sprite_Layer_testFollowMode(WithBones_Sprite_Layer* self, WithBones_Sprite_Layer_FollowMode followMode) {
	return ((followMode == self->followMode[0]) ||
			(followMode == self->followMode[1]) ||
			(followMode == self->followMode[2]) ||
			(followMode == self->followMode[3]));

}
WithBones_Sprite_Layer* WithBones_Sprite_Layer_newChild(WithBones_Sprite_Layer* self) {
	WithBones_Sprite_Layer* newChild = (WithBones_Sprite_Layer*)R_ObjectArray_addManagedPointer(self->children, (R_ObjectArray_Allocator)WithBones_Sprite_Layer_alloc);
	return newChild;
}

WithBones_Sprite_Layer* WithBones_Sprite_Layer_findLayerWithName(WithBones_Sprite_Layer* self, const char* searchName) {
	if (searchName == NULL) return NULL;
	if (strcmp(searchName, R_String_getString(self->name)) == 0) return self;
	for (int i=0; i<R_ObjectArray_length(self->children); i++) {
		WithBones_Sprite_Layer* returnedLayer = WithBones_Sprite_Layer_findLayerWithName(R_ObjectArray_pointerAtIndex(self->children, i), searchName);
		if (returnedLayer != NULL) return returnedLayer;
	}
	return NULL;
}

WithBones_Sprite_Animation* WithBones_Sprite_Layer_newAnimation(WithBones_Sprite_Layer* self, const char* animationName) {
	return WithBones_Sprite_AnimationController_newAnimation(self->animationController, animationName);
}
WithBones_Sprite_Animation* WithBones_Sprite_Layer_getAnimation(WithBones_Sprite_Layer* self, const char* animationName) {
	return WithBones_Sprite_AnimationController_getAnimation(self->animationController, animationName);
}

void WithBones_Sprite_Layer_addAnimationSelection(WithBones_Sprite_Layer* self, const char* animationName, float startTime) {
	WithBones_Sprite_AnimationController_addSelection(self->animationController, animationName, startTime);
	for (int i=0; i<R_ObjectArray_length(self->children); i++) {
		WithBones_Sprite_Layer_addAnimationSelection(R_ObjectArray_pointerAtIndex(self->children, i), animationName, startTime);
	}
}
void WithBones_Sprite_Layer_removeAnimationSelection(WithBones_Sprite_Layer* self, const char* animationName) {
	WithBones_Sprite_AnimationController_removeSelection(self->animationController, animationName);
	for (int i=0; i<R_ObjectArray_length(self->children); i++) {
		WithBones_Sprite_Layer_removeAnimationSelection(R_ObjectArray_pointerAtIndex(self->children, i), animationName);
	}
}
void WithBones_Sprite_Layer_resetAnimationSelection(WithBones_Sprite_Layer* self, const char* animationName) {
	WithBones_Sprite_AnimationController_resetSelection(self->animationController, animationName);
	for (int i=0; i<R_ObjectArray_length(self->children); i++) {
		WithBones_Sprite_Layer_resetAnimationSelection(R_ObjectArray_pointerAtIndex(self->children, i), animationName);
	}
}


void WithBones_Sprite_Layer_advanceTime(WithBones_Sprite_Layer* self, float relativeTime) {
	WithBones_Sprite_Layer_setTime(self, self->currentTime + relativeTime);
}
void WithBones_Sprite_Layer_setTime(WithBones_Sprite_Layer* self, float absoluteTime) {
	WithBones_Sprite_Layer_internalSetTime(self, absoluteTime, WithBones_2DGL_Matrix_Identity());
}
void WithBones_Sprite_Layer_internalSetTime(WithBones_Sprite_Layer* self, float absoluteTime, WithBones_2DGL_Matrix currentMatrix) {
	self->currentTime = absoluteTime;
	memcpy(&(self->currentMatrix), &currentMatrix, sizeof(WithBones_2DGL_Matrix));

	WithBones_Sprite_AnimationController_updateCurrentFrame(self->animationController, self->currentFrame, absoluteTime);
	WithBones_2DGL_Matrix_transform(&(self->currentMatrix),
		WithBones_2DGL_Vertex_XYMake(self->currentFrame[WithBones_Animation_Keyframe_Type_Translation].x,    self->currentFrame[WithBones_Animation_Keyframe_Type_Translation].y),
		WithBones_2DGL_Vertex_XYMake(self->currentFrame[WithBones_Animation_Keyframe_Type_RotationCentre].x, self->currentFrame[WithBones_Animation_Keyframe_Type_RotationCentre].y),
		WithBones_2DGL_Vertex_XYMake(self->currentFrame[WithBones_Animation_Keyframe_Type_Scale].x,          self->currentFrame[WithBones_Animation_Keyframe_Type_Scale].y),
		WithBones_2DGL_Vertex_ZMake (self->currentFrame[WithBones_Animation_Keyframe_Type_Rotation].z)
	);

	for (int i=0; i<R_ObjectArray_length(self->children); i++)
		WithBones_Sprite_Layer_internalSetTime(R_ObjectArray_pointerAtIndex(self->children, i), absoluteTime, self->currentMatrix);
}

WithBones_Sprite_Mesh* WithBones_Sprite_Layer_renderToMesh(WithBones_Sprite_Layer* self, WithBones_Sprite_Mesh* mesh) {
	WithBones_Sprite_Mesh_beginCompiling(mesh);
	int renderOrder = WithBones_Sprite_Layer_findLowestRenderOrder(self);
	do {
		WithBones_Sprite_Layer_internalRenderOrderToMesh(self, renderOrder, mesh, self->currentMatrix);
	} while (WithBones_Sprite_Layer_findNextRenderOrder(self, &renderOrder));

	WithBones_Sprite_Mesh_endCompiling(mesh);
	return mesh;
}

int WithBones_Sprite_Layer_findLowestRenderOrder(WithBones_Sprite_Layer* self) {
	int lowestRenderOrder = self->renderOrder;
	for (int i=0; i<R_ObjectArray_length(self->children); i++) {
		int thisRenderOrder = WithBones_Sprite_Layer_findLowestRenderOrder(R_ObjectArray_pointerAtIndex(self->children, i));
		if (thisRenderOrder < lowestRenderOrder) {
			lowestRenderOrder = thisRenderOrder;
		}
	}
	return lowestRenderOrder;
}

bool WithBones_Sprite_Layer_findNextRenderOrder(WithBones_Sprite_Layer* self, int* renderOrder) {
	int nextRenderOrder = *renderOrder;
	for (int i=0; i<R_ObjectArray_length(self->children); i++) {
		int thisRenderOrder = WithBones_Sprite_Layer_findLowestRenderOrder(R_ObjectArray_pointerAtIndex(self->children, i));
		if ((thisRenderOrder > *renderOrder) && (thisRenderOrder < nextRenderOrder)) {
			nextRenderOrder = thisRenderOrder;
		}
	}
	if (nextRenderOrder != *renderOrder) {
		*renderOrder = nextRenderOrder;
		return true;
	}
	return false;
}

void WithBones_Sprite_Layer_internalRenderOrderToMesh(WithBones_Sprite_Layer* self, int renderOrder, WithBones_Sprite_Mesh* mesh, WithBones_2DGL_Matrix currentMatrix) {
	if (renderOrder == self->renderOrder) {
		WithBones_Sprite_Layer_internalRenderToMesh(self, mesh, currentMatrix);
	}

	//move to children
    for (int i=0; i<R_ObjectArray_length(self->children); i++) {
        WithBones_Sprite_Layer_internalRenderOrderToMesh(R_ObjectArray_pointerAtIndex(self->children, i), renderOrder, mesh, currentMatrix);
    }
}

void WithBones_Sprite_Layer_internalRenderToMesh(WithBones_Sprite_Layer* self, WithBones_Sprite_Mesh* mesh, WithBones_2DGL_Matrix currentMatrix) {
	bool indyPolygon = WithBones_Sprite_Layer_isIndependentFollowMode(self);
	WithBones_2DGL_Vertex vertices[5];

	//Step 1: Matrix Setup
	WithBones_2DGL_Matrix matricii[WithBones_Sprite_Layer_FollowMode_Count];
	for (int i=0; i<WithBones_Sprite_Layer_FollowMode_Count; i++) matricii[i] = self->currentMatrix;
	if (indyPolygon == NO) { //if we're going to need more than the layer's current matrix: calculate all of them
		matricii[WithBones_Sprite_Layer_FollowMode_LinkParent] = currentMatrix;
		matricii[WithBones_Sprite_Layer_FollowMode_FollowParent] = currentMatrix;
		WithBones_2DGL_Matrix_blendMatrix(&(self->currentMatrix), &currentMatrix, 0.5f, &(matricii[WithBones_Sprite_Layer_FollowMode_FollowParent]));

		if (R_ObjectArray_length(self->children) > 0) {
			WithBones_Sprite_Layer* child = R_ObjectArray_pointerAtIndex(self->children, 0);
			WithBones_2DGL_Matrix childMatrix = WithBones_Sprite_Layer_getTransformMatrix(child);
			matricii[WithBones_Sprite_Layer_FollowMode_LinkChild0] = childMatrix;
			WithBones_2DGL_Matrix_blendMatrix(&(self->currentMatrix), &childMatrix, 0.5f, &(matricii[WithBones_Sprite_Layer_FollowMode_FollowChild0]));
		}
		if (R_ObjectArray_length(self->children) > 1) {
			WithBones_Sprite_Layer* child = R_ObjectArray_pointerAtIndex(self->children, 1);
			WithBones_2DGL_Matrix childMatrix = WithBones_Sprite_Layer_getTransformMatrix(child);
			matricii[WithBones_Sprite_Layer_FollowMode_LinkChild1] = childMatrix;
			WithBones_2DGL_Matrix_blendMatrix(&(self->currentMatrix), &childMatrix, 0.5f, &(matricii[WithBones_Sprite_Layer_FollowMode_FollowChild1]));
		}
		if (R_ObjectArray_length(self->children) > 2) {
			WithBones_Sprite_Layer* child = R_ObjectArray_pointerAtIndex(self->children, 2);
			WithBones_2DGL_Matrix childMatrix = WithBones_Sprite_Layer_getTransformMatrix(child);
			matricii[WithBones_Sprite_Layer_FollowMode_LinkChild2] = childMatrix;
			WithBones_2DGL_Matrix_blendMatrix(&(self->currentMatrix), &childMatrix, 0.5f, &(matricii[WithBones_Sprite_Layer_FollowMode_FollowChild2]));
		}
		if (R_ObjectArray_length(self->children) > 3) {
			WithBones_Sprite_Layer* child = R_ObjectArray_pointerAtIndex(self->children, 3);
			WithBones_2DGL_Matrix childMatrix = WithBones_Sprite_Layer_getTransformMatrix(child);
			matricii[WithBones_Sprite_Layer_FollowMode_LinkChild3] = childMatrix;
			WithBones_2DGL_Matrix_blendMatrix(&(self->currentMatrix), &childMatrix, 0.5f, &(matricii[WithBones_Sprite_Layer_FollowMode_FollowChild3]));
		}
	}

	//Step 2: Vertex Setup
	for (int i=0; i<4; i++) {
		int thisFollowMode = self->followMode[i];
		WithBones_2DGL_Matrix thisMatrix = matricii[thisFollowMode];

		vertices[i] = self->vertices[i];
		WithBones_2DGL_Matrix_transformVertex(&thisMatrix, &(vertices[i]));

	}

	//Center-Vertex Setup
	if (indyPolygon == NO) { //only if center vertex is required
		vertices[4] = WithBones_Sprite_Layer_GetCenterVertex(vertices);
	}

	if (indyPolygon == NO) {
		for (int currentIndex = 0; currentIndex < 12; currentIndex++) {
			int currentVertex;
			switch (currentIndex) {
				case 0: currentVertex = 0; break;
				case 1: currentVertex = 1; break;
				case 2: currentVertex = 4; break;
				case 3: currentVertex = 1; break;
				case 4: currentVertex = 3; break;
				case 5: currentVertex = 4; break;
				case 6: currentVertex = 3; break;
				case 7: currentVertex = 2; break;
				case 8: currentVertex = 4; break;
				case 9: currentVertex = 2; break;
				case 10: currentVertex = 0; break;
				case 11: currentVertex = 4; break;
			}

			self->colourBuffer[currentIndex][0] = 1.0f;
			self->colourBuffer[currentIndex][1] = 1.0f;
			self->colourBuffer[currentIndex][2] = 1.0f;
			self->colourBuffer[currentIndex][3] = 1.0f;

			self->vertexBuffer[currentIndex][0] = vertices[currentVertex].x;
			self->vertexBuffer[currentIndex][1] = vertices[currentVertex].y;
			self->vertexBuffer[currentIndex][2] = vertices[currentVertex].z;
		}
        WithBones_Sprite_Mesh_addVertices(mesh, (float*)self->vertexBuffer, (float*)self->texBuffer, (float*)self->colourBuffer, 12);
	}
	else {
		for (int currentIndex = 0; currentIndex < 6; currentIndex++) {
			int currentVertex;
			switch (currentIndex) {
				case 0: currentVertex = 0; break;
				case 1: currentVertex = 1; break;
				case 2: currentVertex = 3; break;
				case 3: currentVertex = 0; break;
				case 4: currentVertex = 3; break;
				case 5: currentVertex = 2; break;
			}

			self->vertexBuffer[currentIndex][0] = vertices[currentVertex].x;
			self->vertexBuffer[currentIndex][1] = vertices[currentVertex].y;
			self->vertexBuffer[currentIndex][2] = vertices[currentVertex].z;

			self->colourBuffer[currentIndex][0] = 1.0f;
			self->colourBuffer[currentIndex][1] = 1.0f;
			self->colourBuffer[currentIndex][2] = 1.0f;
			self->colourBuffer[currentIndex][3] = 1.0f;
		}

        WithBones_Sprite_Mesh_addVertices(mesh, (float*)self->vertexBuffer, (float*)self->texBuffer, (float*)self->colourBuffer, 6);
	}
}

WithBones_2DGL_Matrix WithBones_Sprite_Layer_getTransformMatrix(WithBones_Sprite_Layer* self) {
	return self->currentMatrix;
}

WithBones_2DGL_Vertex WithBones_Sprite_Layer_GetCenterVertex(WithBones_2DGL_Vertex* vertices) {
	//transformed weighting
	float cornerdistX = vertices[0].x-vertices[3].x;
	float cornerdistY = vertices[0].y-vertices[3].y;
	float corner1distMag = sqrtf(cornerdistX*cornerdistX+cornerdistY*cornerdistY);
	cornerdistX = vertices[1].x-vertices[2].x;
	cornerdistY = vertices[1].y-vertices[2].y;
	float corner2distMag = sqrt(cornerdistX*cornerdistX+cornerdistY*cornerdistY);
	float corner1weight = corner2distMag;
	float corner2weight = corner1distMag;
	corner1weight *= 2.0f/(corner1distMag+corner2distMag);
	corner2weight *= 2.0f/(corner1distMag+corner2distMag);

	//5th-wheel weighted average
	WithBones_2DGL_Vertex output;
	output.x = corner1weight*(vertices[0].x + vertices[3].x)*0.25f + corner2weight*(vertices[2].x + vertices[1].x)*0.25f;
	output.y = corner1weight*(vertices[0].y + vertices[3].y)*0.25f + corner2weight*(vertices[2].y + vertices[1].y)*0.25f;
	output.z = 0.0f;

	return output;
}


R_Dictionary* WithBones_Sprite_Layer_toWhit(WithBones_Sprite_Layer* self, R_Dictionary* whit) {
	whit = R_Dictionary_reset(whit);
	R_Dictionary_setString(whit, "name", R_String_getString(self->name));
	R_Dictionary_setInt(whit, "render_order", self->renderOrder);
	R_Dictionary* animationControllerWhit = R_Dictionary_setObject(whit, "animation_controller");
	if (WithBones_Sprite_AnimationController_toWhit(self->animationController, animationControllerWhit) == NULL) return NULL;

	for (int i=0; i<4; i++) {
		R_Dictionary* vertexWhit = R_Dictionary_addToArray(whit, "vertices");
		R_Dictionary_setFloat(vertexWhit, "x", self->vertices[i].x);
		R_Dictionary_setFloat(vertexWhit, "y", self->vertices[i].y);
		R_Dictionary_setInt(vertexWhit, "follow_mode", self->followMode[i]);
	}

	for (int i=0; i<R_ObjectArray_length(self->children); i++) {
		WithBones_Sprite_Layer* child = R_ObjectArray_pointerAtIndex(self->children, i);
		R_Dictionary* childWhit = R_Dictionary_addToArray(whit, "children");
		if (WithBones_Sprite_Layer_toWhit(child, childWhit) == NULL) return NULL;
	}

	return whit;
}

WithBones_Sprite_Layer* WithBones_Sprite_Layer_fromWhit(WithBones_Sprite_Layer* self, R_Dictionary* whit) {
	WithBones_Sprite_Layer_reset(self);
	WithBones_Sprite_Layer_setName(self, R_Dictionary_getString(whit, "name"));
	self->renderOrder = R_Dictionary_getInt(whit, "render_order");
	R_Dictionary* animationControllerWhit = R_Dictionary_getObject(whit, "animation_controller");
	if (WithBones_Sprite_AnimationController_fromWhit(self->animationController, animationControllerWhit) == NULL) return NULL;

	for (int i=0; (i<4 && i<R_Dictionary_getArraySize(whit, "vertices")); i++) {
		R_Dictionary* vertexWhit = R_Dictionary_getArrayIndex(whit, "vertices", i);
		self->vertices[i].x = R_Dictionary_getFloat(vertexWhit, "x");
		self->vertices[i].y = R_Dictionary_getFloat(vertexWhit, "y");
		self->followMode[i] = R_Dictionary_getInt(vertexWhit, "follow_mode");
	}

	for (int i=0; i<R_Dictionary_getArraySize(whit, "children"); i++) {
		R_Dictionary* childWhit = R_Dictionary_getArrayIndex(whit, "children", i);
		WithBones_Sprite_Layer* child = WithBones_Sprite_Layer_newChild(self);
		if (WithBones_Sprite_Layer_fromWhit(child, childWhit) == NULL) return NULL;
	}


	WithBones_Sprite_Layer_resetInternalBuffers(self);
	return self;
}
