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

#include "WithBones_Sprite_Layer_internal.h"
#include <limits.h>
#include "WithBones_2DGL.h"
#include <stdlib.h>
#include "ObjCTypes.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "../internal/WithBones_JSON.h"
#include "../internal/WithBones_Storage.h"
#include "WithBones_Sprite_AnimationController.h"
#include <stdbool.h>

void WithBones_Sprite_Layer_resetInternalBuffers(WithBones_Sprite_Layer* self);
void WithBones_Sprite_Layer_internalRenderToMesh(WithBones_Sprite_Layer* self, WithBones_Sprite_Mesh* mesh, WithBones_2DGL_Matrix currentMatrix);
bool WithBones_Sprite_Layer_isIndependentFollowMode(WithBones_Sprite_Layer* self);
bool WithBones_Sprite_Layer_testFollowMode(WithBones_Sprite_Layer* self, WithBones_Sprite_Layer_FollowMode followMode);
WithBones_2DGL_Matrix WithBones_Sprite_Layer_getTransformMatrix(WithBones_Sprite_Layer* self);
WithBones_2DGL_Vertex WithBones_Sprite_Layer_GetCenterVertex(WithBones_2DGL_Vertex* vertices);


WB_DEFINE_ARRAY(ChildLayers, WithBones_Sprite_Layer*)

struct WithBones_Sprite_Layer {
    ChildLayers children;
	WithBones_Sprite_AnimationController* animationController;
	WithBones_Sprite_Animation_Frame currentFrame[WithBones_Animation_Keyframe_Type_Size];

	char* name;
	int renderOrder;
    bool hidden;

	WithBones_2DGL_Vertex vertices[4];
	WithBones_Sprite_Layer_FollowMode followMode[4];

	float currentTime;

	float compoundColour[4];
	WithBones_2DGL_Matrix currentMatrix;

	float vertexBuffer[12][3];
	float texBuffer[12][2];
	float colourBuffer[12][4];
};

static void freeChildLayers(WithBones_Sprite_Layer* self) {
	for (int i = 0; i < self->children.count; ++i)
		WithBones_Sprite_Layer_free(self->children.items[i]);
	free(self->children.items);
	self->children = (ChildLayers){0};
}

WithBones_Sprite_Layer* WithBones_Sprite_Layer_alloc(void) {
	WithBones_Sprite_Layer* self = calloc(1, sizeof(*self));
	if (!self) return NULL;
	if (!wb_setString(&self->name, "Unnamed Layer")) {
		free(self);
		return NULL;
	}
	self->animationController = WithBones_Sprite_AnimationController_alloc();
	if (!self->animationController) {
		free(self->name);
		free(self);
		return NULL;
	}
	self->currentMatrix = WithBones_2DGL_Matrix_Identity();
	WithBones_Sprite_Layer_resetInternalBuffers(self);
	return self;
}

WithBones_Sprite_Layer* WithBones_Sprite_Layer_reset(WithBones_Sprite_Layer* self) {
	freeChildLayers(self);
	WithBones_Sprite_AnimationController_reset(self->animationController);
	WithBones_Sprite_Layer_setName(self, "Unnamed Layer");

	self->currentMatrix = WithBones_2DGL_Matrix_Identity();
	self->renderOrder = 0;
    self->hidden = false;
	self->currentTime = 0.0f;

	for (int i=0; i<4; i++) {
		self->vertices[i] = WithBones_2DGL_Vertex_XYMake(0.0f, 0.0f);
		self->followMode[i] = WithBones_Sprite_Layer_FollowMode_Independent;
	}

	WithBones_Sprite_Layer_resetInternalBuffers(self);

	return self;
}
WithBones_Sprite_Layer* WithBones_Sprite_Layer_free(WithBones_Sprite_Layer* self) {
	freeChildLayers(self);
	self->animationController = WithBones_Sprite_AnimationController_free(self->animationController);
	free(self->name);

	free(self);
	return NULL;
}


void WithBones_Sprite_Layer_setName(WithBones_Sprite_Layer* self, const char* name) {
	wb_setString(&self->name, name);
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
	if (!ChildLayers_reserveOne(&self->children)) return NULL;
	WithBones_Sprite_Layer* newChild = WithBones_Sprite_Layer_alloc();
	if (newChild) self->children.items[self->children.count++] = newChild;
	return newChild;
}

WithBones_Sprite_Layer* WithBones_Sprite_Layer_findLayerWithName(WithBones_Sprite_Layer* self, const char* searchName) {
	if (searchName == NULL) return NULL;
	if (strcmp(searchName, self->name) == 0) return self;
	for (int i=0; i<self->children.count; i++) {
		WithBones_Sprite_Layer* returnedLayer = WithBones_Sprite_Layer_findLayerWithName(self->children.items[i], searchName);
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
	for (int i=0; i<self->children.count; i++) {
		WithBones_Sprite_Layer_addAnimationSelection(self->children.items[i], animationName, startTime);
	}
}
void WithBones_Sprite_Layer_removeAnimationSelection(WithBones_Sprite_Layer* self, const char* animationName) {
	WithBones_Sprite_AnimationController_removeSelection(self->animationController, animationName);
	for (int i=0; i<self->children.count; i++) {
		WithBones_Sprite_Layer_removeAnimationSelection(self->children.items[i], animationName);
	}
}
void WithBones_Sprite_Layer_resetAnimationSelection(WithBones_Sprite_Layer* self, const char* animationName) {
	WithBones_Sprite_AnimationController_resetSelection(self->animationController, animationName);
	for (int i=0; i<self->children.count; i++) {
		WithBones_Sprite_Layer_resetAnimationSelection(self->children.items[i], animationName);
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

	for (int i=0; i<self->children.count; i++)
		WithBones_Sprite_Layer_internalSetTime(self->children.items[i], absoluteTime, self->currentMatrix);
}

const WithBones_2DGL_Matrix* WithBones_Sprite_Layer_getMatrix(const WithBones_Sprite_Layer* self) {
	return &self->currentMatrix;
}

WithBones_Sprite_Layer* WithBones_Sprite_Layer_childAt(WithBones_Sprite_Layer* self, int index) {
    if (index < 0 || index >= self->children.count) return NULL;
    return self->children.items[index];
}

WithBones_Sprite_Mesh* WithBones_Sprite_Layer_renderToMesh(WithBones_Sprite_Layer* self, WithBones_Sprite_Mesh* mesh) {
    WithBones_Sprite_Mesh_beginCompiling(mesh);
    int order = INT_MIN;
    for (;;) {
        int next = order;
        WithBones_Sprite_Layer_renderPass(self, mesh, self->currentMatrix, order, &next);
        if (next == order) break;
        order = next;
    }
    WithBones_Sprite_Mesh_endCompiling(mesh);
    return mesh;
}

void WithBones_Sprite_Layer_renderPass(WithBones_Sprite_Layer* self, WithBones_Sprite_Mesh* mesh,
                                      WithBones_2DGL_Matrix parent, int order, int* next) {
    if (!self->hidden) {
        if (self->renderOrder == order)
            WithBones_Sprite_Layer_internalRenderToMesh(self, mesh, parent);
        else if (self->renderOrder > order && (*next == order || self->renderOrder < *next))
            *next = self->renderOrder;
    }
    for (int i = 0; i < self->children.count; ++i)
        WithBones_Sprite_Layer_renderPass(WithBones_Sprite_Layer_childAt(self, i), mesh, self->currentMatrix, order, next);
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

		if (self->children.count > 0) {
			WithBones_Sprite_Layer* child = self->children.items[0];
			WithBones_2DGL_Matrix childMatrix = WithBones_Sprite_Layer_getTransformMatrix(child);
			matricii[WithBones_Sprite_Layer_FollowMode_LinkChild0] = childMatrix;
			WithBones_2DGL_Matrix_blendMatrix(&(self->currentMatrix), &childMatrix, 0.5f, &(matricii[WithBones_Sprite_Layer_FollowMode_FollowChild0]));
		}
		if (self->children.count > 1) {
			WithBones_Sprite_Layer* child = self->children.items[1];
			WithBones_2DGL_Matrix childMatrix = WithBones_Sprite_Layer_getTransformMatrix(child);
			matricii[WithBones_Sprite_Layer_FollowMode_LinkChild1] = childMatrix;
			WithBones_2DGL_Matrix_blendMatrix(&(self->currentMatrix), &childMatrix, 0.5f, &(matricii[WithBones_Sprite_Layer_FollowMode_FollowChild1]));
		}
		if (self->children.count > 2) {
			WithBones_Sprite_Layer* child = self->children.items[2];
			WithBones_2DGL_Matrix childMatrix = WithBones_Sprite_Layer_getTransformMatrix(child);
			matricii[WithBones_Sprite_Layer_FollowMode_LinkChild2] = childMatrix;
			WithBones_2DGL_Matrix_blendMatrix(&(self->currentMatrix), &childMatrix, 0.5f, &(matricii[WithBones_Sprite_Layer_FollowMode_FollowChild2]));
		}
		if (self->children.count > 3) {
			WithBones_Sprite_Layer* child = self->children.items[3];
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


bool WithBones_Sprite_Layer_toJSON(WithBones_Sprite_Layer* self, yyjson_mut_doc* doc, yyjson_mut_val* object) {
	if (!yyjson_mut_obj_add_str(doc, object, "name", self->name) ||
		!yyjson_mut_obj_add_int(doc, object, "render_order", self->renderOrder)) return false;
	if (self->hidden && !yyjson_mut_obj_add_int(doc, object, "hidden", 1)) return false;
	yyjson_mut_val* controller = yyjson_mut_obj_add_obj(doc, object, "animation_controller");
	if (!controller || !WithBones_Sprite_AnimationController_toJSON(self->animationController, doc, controller)) return false;

	yyjson_mut_val* vertices = yyjson_mut_obj_add_arr(doc, object, "vertices");
	for (int i=0; i<4; i++) {
		yyjson_mut_val* vertex = yyjson_mut_arr_add_obj(doc, vertices);
		if (!vertex ||
			!yyjson_mut_obj_add_float(doc, vertex, "x", self->vertices[i].x) ||
			!yyjson_mut_obj_add_float(doc, vertex, "y", self->vertices[i].y) ||
			!yyjson_mut_obj_add_int(doc, vertex, "follow_mode", self->followMode[i])) return false;
	}

	yyjson_mut_val* children = yyjson_mut_obj_add_arr(doc, object, "children");
	for (int i=0; i<self->children.count; i++) {
		yyjson_mut_val* child = yyjson_mut_arr_add_obj(doc, children);
		if (!child || !WithBones_Sprite_Layer_toJSON(self->children.items[i], doc, child)) return false;
	}

	return children != NULL;
}

WithBones_Sprite_Layer* WithBones_Sprite_Layer_fromJSON(WithBones_Sprite_Layer* self, yyjson_val* object) {
	const char* name = yyjson_get_str(yyjson_obj_get(object, "name"));
	yyjson_val* controller = yyjson_obj_get(object, "animation_controller");
	if (!name || !yyjson_is_obj(controller)) return NULL;
	WithBones_Sprite_Layer_reset(self);
	self->hidden = wb_getInt(object, "hidden") != 0;
	WithBones_Sprite_Layer_setName(self, name);
	self->renderOrder = wb_getInt(object, "render_order");
	if (!WithBones_Sprite_AnimationController_fromJSON(self->animationController, controller)) return NULL;

	size_t i, count;
	yyjson_val* data;
	yyjson_arr_foreach(yyjson_obj_get(object, "vertices"), i, count, data) {
		if (i >= 4) break;
		self->vertices[i].x = wb_getFloat(data, "x");
		self->vertices[i].y = wb_getFloat(data, "y");
		int mode = wb_getInt(data, "follow_mode");
		if (mode < 0 || mode >= WithBones_Sprite_Layer_FollowMode_Count) return NULL;
		self->followMode[i] = mode;
	}

	yyjson_arr_foreach(yyjson_obj_get(object, "children"), i, count, data) {
		WithBones_Sprite_Layer* child = WithBones_Sprite_Layer_newChild(self);
		if (!child || !WithBones_Sprite_Layer_fromJSON(child, data)) return NULL;
	}

	WithBones_Sprite_Layer_resetInternalBuffers(self);
	return self;
}
