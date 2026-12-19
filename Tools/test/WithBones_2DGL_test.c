#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "WithBones_2DGL.h"

int main(void) {
	//testing identity matrix doesn't change vertex
	WithBones_2DGL_Matrix matrixIdent = WithBones_2DGL_Matrix_Identity();
	WithBones_2DGL_Matrix matrix = matrixIdent;
	WithBones_2DGL_Vertex vertexX = WithBones_2DGL_Vertex_XYMake(1.0f, 0.0f);
	WithBones_2DGL_Vertex vertexY = WithBones_2DGL_Vertex_XYMake(0.0f, 1.0f);
	WithBones_2DGL_Vertex vertex = vertexX;
	WithBones_2DGL_Matrix_transformVertex(&matrix, &vertex);
	assert(memcmp(&vertex, &vertexX, sizeof(WithBones_2DGL_Vertex)) == 0);
	vertex = vertexY;
	WithBones_2DGL_Matrix_transformVertex(&matrix, &vertex);
	assert(memcmp(&vertex, &vertexY, sizeof(WithBones_2DGL_Vertex)) == 0);

//WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_transform(WithBones_2DGL_Matrix* matrix, WithBones_2DGL_Vertex* translation, WithBones_2DGL_Vertex* center, WithBones_2DGL_Vertex* scale, WithBones_2DGL_Vertex* rotation);
	WithBones_2DGL_Matrix_transform(&matrix, WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(1.0f,1.0f), WithBones_2DGL_Vertex_ZMake(0.0f));
	assert(memcmp(&matrix, &matrixIdent, sizeof(WithBones_2DGL_Matrix)) == 0);

	//testing rotation transform
	WithBones_2DGL_Matrix_initIdentity(&matrix);
	WithBones_2DGL_Matrix_transform(&matrix, WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(1.0f,1.0f), WithBones_2DGL_Vertex_ZMake(90.0f));
	vertex = WithBones_2DGL_Vertex_XYMake(0.0f, 1.0f);
	WithBones_2DGL_Matrix_transformVertex(&matrix, &vertex);
	//assert(memcmp(&vertex, &vertexX, sizeof(WithBones_2DGL_Vertex)) == 0); //This assert fails because we only get 7 digits of precision
	assert(vertex.x == -1.0f);
	assert(vertex.y < 0.000001f && vertex.y > -0.000001f); //close enough to zero...
	assert(vertex.z == 0.0f);

	//testing scale transform
	WithBones_2DGL_Matrix_initIdentity(&matrix);
	WithBones_2DGL_Matrix_transform(&matrix, WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(2.0f,2.0f), WithBones_2DGL_Vertex_ZMake(0.0f));
	vertex = WithBones_2DGL_Vertex_XYMake(0.75f, 0.5f);
	WithBones_2DGL_Matrix_transformVertex(&matrix, &vertex);
	assert(vertex.x == 1.5f);
	assert(vertex.y == 1.0f);
	assert(vertex.z == 0.0f);

	//testing translation transform
	WithBones_2DGL_Matrix_initIdentity(&matrix);
	WithBones_2DGL_Matrix_transform(&matrix, WithBones_2DGL_Vertex_XYMake(50.0f,0.0f), WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(1.0f,1.0f), WithBones_2DGL_Vertex_ZMake(0.0f));
	vertex = WithBones_2DGL_Vertex_XYMake(0.75f, 0.5f);
	WithBones_2DGL_Matrix_transformVertex(&matrix, &vertex);
	assert(vertex.data[0] == 50.75f);
	assert(vertex.data[1] == 0.5f);
	assert(vertex.data[2] == 0.0f);

	//testing rotation with a different center-point
	WithBones_2DGL_Matrix_initIdentity(&matrix);
	WithBones_2DGL_Matrix_transform(&matrix, WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(0.0f,2.0f), WithBones_2DGL_Vertex_XYMake(1.0f,1.0f), WithBones_2DGL_Vertex_ZMake(90.0f));
	vertex = WithBones_2DGL_Vertex_XYMake(0.0f, 1.0f);
	WithBones_2DGL_Matrix_transformVertex(&matrix, &vertex);
	assert(vertex.data[0] == 1.0f);
	assert(vertex.data[1] == 2.0f);
	assert(vertex.data[2] == 0.0f);

	//testing cascaded transforms
	WithBones_2DGL_Matrix_initIdentity(&matrix);
	WithBones_2DGL_Matrix_transform(&matrix, WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(2.0f,2.0f), WithBones_2DGL_Vertex_ZMake(0.0f));
	WithBones_2DGL_Matrix_transform(&matrix, WithBones_2DGL_Vertex_XYMake(0.0f,0.0f), WithBones_2DGL_Vertex_XYMake(0.0f,2.0f), WithBones_2DGL_Vertex_XYMake(1.0f,1.0f), WithBones_2DGL_Vertex_ZMake(90.0f));
	vertex = WithBones_2DGL_Vertex_XYMake(0.0f, 1.0f);
	WithBones_2DGL_Matrix_transformVertex(&matrix, &vertex);
	assert(vertex.data[0] == 2.0f);
	assert(vertex.data[1] == 4.0f);
	assert(vertex.data[2] == 0.0f);


	printf("Pass\n");
}
