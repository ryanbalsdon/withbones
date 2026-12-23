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

#ifndef WithBones_2DGL_h
#define WithBones_2DGL_h

typedef struct {
	union {
		float data[16];
		struct {
			float m11, m12, m13, m14;
			float m21, m22, m23, m24;
			float m31, m32, m33, m34;
			float m41, m42, m43, m44;
		};
	};
} WithBones_2DGL_Matrix;

typedef struct {
	union {
		float data[3];
		struct {
			float x, y, z;
		};
	};
} WithBones_2DGL_Vertex;

WithBones_2DGL_Vertex WithBones_2DGL_Vertex_Make(float x, float y, float z);
WithBones_2DGL_Vertex WithBones_2DGL_Vertex_XYMake(float x, float y);
WithBones_2DGL_Vertex WithBones_2DGL_Vertex_ZMake(float z);
WithBones_2DGL_Matrix WithBones_2DGL_Matrix_Identity(void);

WithBones_2DGL_Vertex* WithBones_2DGL_Matrix_transformVertex(const WithBones_2DGL_Matrix* matrix, WithBones_2DGL_Vertex* vertex);
WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_initWithGLBuffer(WithBones_2DGL_Matrix* matrix);
WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_blendMatrix(WithBones_2DGL_Matrix* matrix, WithBones_2DGL_Matrix* matrixToBlend, float ratio, WithBones_2DGL_Matrix* output);
WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_transform(WithBones_2DGL_Matrix* matrix, WithBones_2DGL_Vertex translation, WithBones_2DGL_Vertex center, WithBones_2DGL_Vertex scale, WithBones_2DGL_Vertex rotation);
WithBones_2DGL_Matrix* WithBones_2DGL_Matrix_initIdentity(WithBones_2DGL_Matrix* matrix);

#endif /* WithBones_2DGL_h */
