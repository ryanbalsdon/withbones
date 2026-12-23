/*
 *    Copyright 2014 Ryan Balsdon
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
#ifdef __linux__
#include <GL/gl.h>
#else
#include <OpenGL/gl.h>
#endif
#include <math.h>
#include <string.h>
#include "WithBones_2DGL.h"


WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_multiply(WithBones_2DGL_Matrix* matrix, WithBones_2DGL_Matrix* matrixToMultiply);



WithBones_2DGL_Vertex WithBones_2DGL_Vertex_Make(float x, float y, float z) {
	WithBones_2DGL_Vertex vertex = {{{x, y, z}}};
	return vertex;
}

WithBones_2DGL_Vertex WithBones_2DGL_Vertex_XYMake(float x, float y) {
	WithBones_2DGL_Vertex vertex = {{{x, y, 0.0f}}};
	return vertex;
}

WithBones_2DGL_Vertex WithBones_2DGL_Vertex_ZMake(float z) {
	WithBones_2DGL_Vertex vertex = {{{0.0f, 0.0f, z}}};
	return vertex;
}

WithBones_2DGL_Vertex* WithBones_2DGL_Matrix_transformVertex(const WithBones_2DGL_Matrix* matrix, WithBones_2DGL_Vertex* vertex) {
    WithBones_2DGL_Vertex input;
    memcpy(&input, vertex, sizeof(WithBones_2DGL_Vertex));

	vertex->x = input.x*matrix->data[0] + input.y*matrix->data[4] + matrix->data[12];
	vertex->y = input.x*matrix->data[1] + input.y*matrix->data[5] + matrix->data[13];
	vertex->z = 0.0f;

	return vertex;
}

WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_initWithGLBuffer(WithBones_2DGL_Matrix* matrix) {
	glGetFloatv (GL_MODELVIEW_MATRIX, matrix->data);
	return matrix;
}

WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_blendMatrix(WithBones_2DGL_Matrix* matrix, WithBones_2DGL_Matrix* matrixToBlend, float ratio, WithBones_2DGL_Matrix* output) {
	int indeciesWeCareAbout[] = {0,4,12,1,5,13};
	for (int i=0; i<sizeof(indeciesWeCareAbout)/sizeof(int); i++) {
		int index = indeciesWeCareAbout[i];
		output->data[index] = ratio*matrix->data[index] + (1-ratio)*matrixToBlend->data[index];
	}
	return output;
}

WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_multiply(WithBones_2DGL_Matrix* matrix, WithBones_2DGL_Matrix* matrixToMultiply) {
	WithBones_2DGL_Matrix input;
    memcpy(&input, matrix, sizeof(WithBones_2DGL_Matrix));
    //memset(matrix, 0, sizeof(WithBones_2DGL_Matrix));

	matrix->data[0] = matrixToMultiply->data[0]*input.data[0]+matrixToMultiply->data[1]*input.data[4];
	matrix->data[1] = matrixToMultiply->data[0]*input.data[1]+matrixToMultiply->data[1]*input.data[5];
	matrix->data[4] = matrixToMultiply->data[4]*input.data[0]+matrixToMultiply->data[5]*input.data[4];
	matrix->data[5] = matrixToMultiply->data[4]*input.data[1]+matrixToMultiply->data[5]*input.data[5];
	matrix->data[12] = matrixToMultiply->data[12]*input.data[0]+matrixToMultiply->data[13]*input.data[4] + input.data[12];
	matrix->data[13] = matrixToMultiply->data[12]*input.data[1]+matrixToMultiply->data[13]*input.data[5] + input.data[13];

	return matrix;
}

WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_transform(WithBones_2DGL_Matrix* matrix, WithBones_2DGL_Vertex translation, WithBones_2DGL_Vertex center, WithBones_2DGL_Vertex scale, WithBones_2DGL_Vertex rotation) {
	float a = rotation.z*0.0174532925199432957692369076848861271344287188854172f; //convert degrees to radians
	float s = sinf(a);
	float c = cosf(a);
	float sXc = scale.x*c;
	float sXs = scale.x*s;
	float sYc = scale.y*c;
	float sYs = scale.y*s;

	WithBones_2DGL_Matrix transform;
	memset(&transform, 0, sizeof(WithBones_2DGL_Matrix));

	transform.data[0] = sXc;
	transform.data[1] = sXs;
	transform.data[4] = -sYs;
	transform.data[5] = sYc;
	transform.data[10] = 1.0f;
	transform.data[12] = -center.x*sXc+center.y*sYs+center.x+translation.x;
	transform.data[13] = -center.x*sXs-center.y*sYc+center.y+translation.y;
	transform.data[15] = 1.0f;

	return WithBones_2DGL_Matrix_multiply(matrix, &transform);
}

WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_initIdentity(WithBones_2DGL_Matrix* matrix) {
	memset(matrix, 0, sizeof(WithBones_2DGL_Matrix));
    matrix->data[0]  = 1.0f;
    matrix->data[5]  = 1.0f;
    matrix->data[10] = 1.0f;
    matrix->data[15] = 1.0f;

    return matrix;
}

WithBones_2DGL_Matrix WithBones_2DGL_Matrix_Identity(void) {
	WithBones_2DGL_Matrix matrix;
	WithBones_2DGL_Matrix_initIdentity(&matrix);
	return matrix;
}
