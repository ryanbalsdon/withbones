#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "WithBones_Sprite_Mesh.h"

float* WithBones_Sprite_Mesh_getVertexBuffer(WithBones_Sprite_Mesh* self);


int main(void) {
	WithBones_Sprite_Mesh* mesh = NULL;
	mesh = WithBones_Sprite_Mesh_alloc();
	mesh = WithBones_Sprite_Mesh_free(mesh);
	assert(mesh == NULL);

	mesh = WithBones_Sprite_Mesh_free(WithBones_Sprite_Mesh_reset(WithBones_Sprite_Mesh_alloc()));
	assert(mesh==NULL);

	mesh = WithBones_Sprite_Mesh_alloc();
	float vertices[] = {0.0f, 0.0f, 0.0f,
						0.5f, 0.0f, 0.0f,
						0.0f, 0.5f, 0.0f};
	float tex[] = { 0.0f, 0.0f,
					1.0f, 0.2f,
					1.0f, 1.0f};
	float colours[] = { 1.0f, 0.0f, 0.0f, 1.0f,
						0.0f, 1.0f, 0.0f, 1.0f,
						0.0f, 0.0f, 1.0f, 1.0f};
	WithBones_Sprite_Mesh_beginCompiling(mesh);
	WithBones_Sprite_Mesh_addVertices(mesh, vertices, tex, colours, 3);
	WithBones_Sprite_Mesh_endCompiling(mesh);

	float* vertexOut = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
	assert(memcmp(vertexOut, vertices, 9*sizeof(float)) == 0);

	//unneccessary visualisation
	float data[16*16*4];
	WithBones_Sprite_Mesh_renderToData(mesh, data, WithBones_Size_Make(16.0f, 16.0f), NULL);
	for (int y=15; y>=0; y--) {
		for (int x=0; x<16; x++) {
			if (data[(x*16+y)*4] >= 0.5f) printf("X");
			else printf(".");
		}
		printf("\n");
	}

	float actualTestDataRGBA[2*2*4];
	WithBones_Sprite_Mesh_renderToData(mesh, actualTestDataRGBA, WithBones_Size_Make(2.0f, 2.0f), NULL);
	float actualTestDataBW[2*2];
	for (int i=0; i<(2*2); i++) actualTestDataBW[i] = actualTestDataRGBA[i*4+3]*(actualTestDataRGBA[i*4+0] + actualTestDataRGBA[i*4+1] + actualTestDataRGBA[i*4+2])/3.0f;
	assert(actualTestDataBW[0] == 1.0f);
	assert(actualTestDataBW[1] == 1.0f);
	assert(actualTestDataBW[2] == 1.0f);
	assert(actualTestDataBW[3] == 0.0f);


	printf("Pass\n");
}
