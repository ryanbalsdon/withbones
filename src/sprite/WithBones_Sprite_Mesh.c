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

#include "WithBones_Sprite_Mesh.h"
#include "OpenGLHelperFunctions.h"
#include "ObjCTypes.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>



struct WithBones_Sprite_Mesh {
    float* vertexArray;
	float* texArray;
	float* colourArray;
	//int* indexArray;
	int currentArrayIndex;
	int arrayCapacity;
	int currentElementIndex;

	int usingColours;
};



WithBones_Sprite_Mesh* WithBones_Sprite_Mesh_alloc(void) {
	WithBones_Sprite_Mesh* self = (WithBones_Sprite_Mesh*)calloc(1,sizeof(WithBones_Sprite_Mesh));
	return self;
}
WithBones_Sprite_Mesh* WithBones_Sprite_Mesh_reset(WithBones_Sprite_Mesh* self) {
	if (self->arrayCapacity > 0) {
        free(self->vertexArray);
        free(self->texArray);
        free(self->colourArray);
        //free(indexArray);
    }

    self->arrayCapacity = 0;
	self->vertexArray = NULL;
	self->texArray = NULL;
	self->colourArray = NULL;
	//self->indexArray = NULL;
	self->currentArrayIndex = 0;
	self->currentElementIndex = 0;
	self->usingColours = NO;

	return self;
}
WithBones_Sprite_Mesh* WithBones_Sprite_Mesh_free(WithBones_Sprite_Mesh* self) {
	WithBones_Sprite_Mesh_reset(self);
    free(self);
    return NULL;
}

int WithBones_Sprite_Mesh_vertexCount(const WithBones_Sprite_Mesh* self) {
    return self->currentArrayIndex;
}

const float* WithBones_Sprite_Mesh_getTexCoordBuffer(const WithBones_Sprite_Mesh* self) {
    return self->texArray;
}

const float* WithBones_Sprite_Mesh_getColourBuffer(const WithBones_Sprite_Mesh* self) {
    return self->colourArray;
}

const float* WithBones_Sprite_Mesh_getVertexBuffer(const WithBones_Sprite_Mesh* self) {
	return self->vertexArray;
}

void WithBones_Sprite_Mesh_increaseCapacityTo(WithBones_Sprite_Mesh* self, int newCapacity) {
	if (newCapacity > self->arrayCapacity)
        WithBones_Sprite_Mesh_changeCapacityTo(self, newCapacity);
}

void WithBones_Sprite_Mesh_changeCapacityTo(WithBones_Sprite_Mesh* self, int newCapacity) {

    if (newCapacity <= self->arrayCapacity) return;
	float* newVertexArray = (float*)malloc(newCapacity*3*sizeof(float));
	float* newTexArray = (float*)malloc(newCapacity*2*sizeof(float));
	float* newColourArray = (float*)malloc(newCapacity*4*sizeof(float));
	//int* newIndexArray = malloc(newCapacity*sizeof(int));

	if (newCapacity >= self->arrayCapacity) {
		for (int i=0; i<self->arrayCapacity; i++) {
			for (int j=i*3; j<(i+1)*3; j++)
				newVertexArray[j] = self->vertexArray[j];
			for (int j=i*2; j<(i+1)*2; j++)
				newTexArray[j] = self->texArray[j];
			for (int j=i*4; j<(i+1)*4; j++)
				newColourArray[j] = self->colourArray[j];
			//newIndexArray[i] = self->indexArray[i];
		}
	}

	if (self->arrayCapacity > 0) {
		free(self->vertexArray);
		free(self->texArray);
		free(self->colourArray);
		//free(self->indexArray);
	}

	self->arrayCapacity = newCapacity;
	self->texArray = newTexArray;
	self->colourArray = newColourArray;
	self->vertexArray = newVertexArray;
	//self->indexArray = newIndexArray;
}

void WithBones_Sprite_Mesh_beginCompiling(WithBones_Sprite_Mesh* self) {
	self->currentArrayIndex = 0;
	self->currentElementIndex = 0;
}
void WithBones_Sprite_Mesh_endCompiling(WithBones_Sprite_Mesh* self) {

}

void WithBones_Sprite_Mesh_addVertices(WithBones_Sprite_Mesh* self, float* vertices, float* tex, float* colours, int count) {
	//printf("add %d\n", count);
	if (self->currentArrayIndex + count > self->arrayCapacity)
        WithBones_Sprite_Mesh_changeCapacityTo(self, self->currentArrayIndex+count);


	int index2 = self->currentArrayIndex*2;
	int index3 = index2 + self->currentArrayIndex;
	int index4 = index3 + self->currentArrayIndex;

	float* vertexArrayAt3 = &self->vertexArray[index3];
	float* texArrayAt2 = &self->texArray[index2];
	float* colourArrayAt4 = &self->colourArray[index4];

	for (int i=0; i<count; i++) {
		int i2 = i*2;
		int i3 = i2+i;
		int i4 = i3+i;
		for (int j=i3; j<i3+3; j++)
			vertexArrayAt3[j] = vertices[j];
		for (int j=i2; j<i2+2; j++)
			texArrayAt2[j] = tex[j];
		if (colours != nil) {
			self->usingColours = YES;
			int alphaIndex = i4+3;
			if (colours[alphaIndex] < 1.0f) {
				for (int j=i4; j<alphaIndex; j++)
					colourArrayAt4[j] = colours[j]*colours[alphaIndex];
				colourArrayAt4[alphaIndex] = colours[alphaIndex];
			}
			else for (int j=i4; j<i4+4; j++)
				colourArrayAt4[j] = colours[j];
			}
		else for (int j=i4; j<i4+4; j++) colourArrayAt4[j] = 1.0f;

		}
	self->currentArrayIndex += count;
	self->currentElementIndex ++;
}

void WithBones_Sprite_Mesh_renderWithTexID(WithBones_Sprite_Mesh* self, int textureID) {
	int boundTexture = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTexture);
	if (textureID != boundTexture)
        glBindTexture(GL_TEXTURE_2D, textureID);
	//glBindTexture(GL_TEXTURE_2D, 0);

	//glDisable(GL_CULL_FACE);
	//glFrontFace(GL_CW);
	glVertexPointer(3, GL_FLOAT, 0, self->vertexArray);
	glTexCoordPointer(2, GL_FLOAT, 0, self->texArray);
	if (self->usingColours) {
		glEnableClientState(GL_COLOR_ARRAY);
		glColorPointer(4, GL_FLOAT, 0, self->colourArray);
		glDrawArrays(GL_TRIANGLES, 0, self->currentArrayIndex);
		glDisableClientState(GL_COLOR_ARRAY);
	}
	else
		glDrawArrays(GL_TRIANGLES, 0, self->currentArrayIndex);

    int glErr = glGetError();
    if (glErr)
        printf("GL Error in WithBones_Sprite_Mesh renderWithTexID: 0x%x\n",glErr);
}

#if TARGET_OS_MAC && !TARGET_OS_IPHONE
// glPolygonMode is not defined in opengl ES so a different way to render wireframe is needed
void WithBones_Sprite_Mesh_renderWireframe(WithBones_Sprite_Mesh* self) {

    glPolygonMode( GL_FRONT_AND_BACK, GL_LINE );
    WithBones_Sprite_Mesh_renderWithTexID(self, 0);
    glPolygonMode( GL_FRONT_AND_BACK, GL_FILL );

    int glErr = glGetError();
    if (glErr) printf("GL Error in WithBones_Sprite_Mesh renderWireframe: 0x%x\n",glErr);
}

#else
void WithBones_Sprite_Mesh_renderWireframe(WithBones_Sprite_Mesh* self) {
    printf("renderWireframe not implemented in iOS\n");
}
#endif

// ---- Software rendering ----
//
// Draws into a grid of RGBA floats, one column after another from the bottom
// up. Colours are premultiplied by alpha and blend like the OpenGL path.

typedef struct {
	float x, y, u, v;
	const float* colour;
} Corner;

// Positive when (x, y) lies to the left of the line from a to b. Always
// measured from the lower end, so two triangles sharing an edge agree exactly.
static float sideOf(const Corner* a, const Corner* b, float x, float y) {
	if (b->y < a->y || (b->y == a->y && b->x < a->x)) return -sideOf(b, a, x, y);
	return (b->x - a->x) * (y - a->y) - (b->y - a->y) * (x - a->x);
}

// A point exactly on an edge belongs only to the triangle below or to the
// right of it, so neighbours never both draw it.
static bool isInside(const Corner* a, const Corner* b, float side) {
	bool ownsEdge = b->y < a->y || (b->y == a->y && b->x < a->x);
	return side > 0 || (side == 0 && ownsEdge);
}

static int clampedIndex(float position, int count) {
	return (int)fminf(fmaxf(position * count, 0), count - 1);
}

static void sampleImage(WithBones_Image image, float u, float v, float rgba[4]) {
	int column = clampedIndex(u, image.width), row = clampedIndex(v, image.height);
	const unsigned char* pixel = image.pixels + 4 * (row * image.width + column);
	rgba[3] = pixel[3] / 255.0f;
	for (int i=0; i<3; i++) rgba[i] = pixel[i] / 255.0f * rgba[3];
}

static void drawTriangle(Corner a, Corner b, Corner c, float* data, int columns, int rows, WithBones_Image image) {
	float area = sideOf(&a, &b, c.x, c.y);
	if (area == 0) return;
	if (area < 0) {
		Corner swap = b; b = c; c = swap;
		area = -area;
	}
	int left   = (int)fmaxf(floorf(fminf(a.x, fminf(b.x, c.x))), 0);
	int bottom = (int)fmaxf(floorf(fminf(a.y, fminf(b.y, c.y))), 0);
	int right  = (int)fminf(ceilf(fmaxf(a.x, fmaxf(b.x, c.x))), columns);
	int top    = (int)fminf(ceilf(fmaxf(a.y, fmaxf(b.y, c.y))), rows);

	for (int column=left; column<right; column++) {
		for (int row=bottom; row<top; row++) {
			float x = column + 0.5f, y = row + 0.5f;
			float sideAB = sideOf(&a, &b, x, y), sideBC = sideOf(&b, &c, x, y), sideCA = sideOf(&c, &a, x, y);
			if (!isInside(&a, &b, sideAB) || !isInside(&b, &c, sideBC) || !isInside(&c, &a, sideCA)) continue;

			// How close the point is to each corner.
			float nearA = sideBC / area, nearB = sideCA / area, nearC = sideAB / area;
			float source[4] = {1, 1, 1, 1};
			if (image.pixels)
				sampleImage(image, nearA*a.u + nearB*b.u + nearC*c.u, nearA*a.v + nearB*b.v + nearC*c.v, source);
			for (int i=0; i<4; i++)
				source[i] *= nearA*a.colour[i] + nearB*b.colour[i] + nearC*c.colour[i];

			float* target = data + 4 * (column * rows + row);
			float showThrough = 1 - source[3];
			for (int i=0; i<4; i++) target[i] = source[i] + target[i] * showThrough;
		}
	}
}

void WithBones_Sprite_Mesh_renderRectToData(WithBones_Sprite_Mesh* self, WithBones_Rect rect, float* data, WithBones_Size size, WithBones_Image image) {
	int columns = (int)size.width, rows = (int)size.height;
	for (int i=0; i<columns*rows*4; i++) data[i] = 0;
	if (rect.size.width <= 0 || rect.size.height <= 0) return;

	for (int first=0; first+2<self->currentArrayIndex; first+=3) {
		Corner corners[3];
		for (int i=0; i<3; i++) {
			const float* position = self->vertexArray + 3 * (first + i);
			const float* tex = self->texArray + 2 * (first + i);
			corners[i] = (Corner){
				(position[0] - rect.origin.x) * columns / rect.size.width,
				(position[1] - rect.origin.y) * rows / rect.size.height,
				tex[0], tex[1], self->colourArray + 4 * (first + i)
			};
		}
		drawTriangle(corners[0], corners[1], corners[2], data, columns, rows, image);
	}
}

void WithBones_Sprite_Mesh_renderToData(WithBones_Sprite_Mesh* self, float* data, WithBones_Size size, WithBones_Texture* texture) {
	WithBones_Rect visible = WithBones_Rect_Make(0, 0, size.width / size.height, 1);
	WithBones_Sprite_Mesh_renderRectToData(self, visible, data, size, WithBones_Texture_getImage(texture));
}

WithBones_Rect WithBones_Sprite_Mesh_bounds(const WithBones_Sprite_Mesh* self) {
	if (self->currentArrayIndex == 0) return WithBones_Rect_Make(0, 0, 0, 0);
	float left = INFINITY, right = -INFINITY, bottom = INFINITY, top = -INFINITY;
	for (int i=0; i<self->currentArrayIndex; i++) {
		const float* position = self->vertexArray + 3*i;
		left   = fminf(left,   position[0]);
		right  = fmaxf(right,  position[0]);
		bottom = fminf(bottom, position[1]);
		top    = fmaxf(top,    position[1]);
	}
	return WithBones_Rect_Make(left, bottom, right - left, top - bottom);
}

void WithBones_Sprite_Mesh_addRect(WithBones_Sprite_Mesh* self, WithBones_Rect rect, const float colour[4]) {
	float left = rect.origin.x, right = left + rect.size.width;
	float bottom = rect.origin.y, top = bottom + rect.size.height;
	// Images are stored from the top down, so v is 1 at the bottom.
	float vertices[] = {left,bottom,0, right,bottom,0, left,top,0,  left,top,0, right,bottom,0, right,top,0};
	float coordinates[] = {0,1, 1,1, 0,0,  0,0, 1,1, 1,0};
	float colours[6][4];
	for (int i=0; i<6; i++)
		for (int j=0; j<4; j++) colours[i][j] = colour[j];
	WithBones_Sprite_Mesh_addVertices(self, vertices, coordinates, colours[0], 6);
}
