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

/* DIVINF is a very specific hack to the renderToData linear math!
 *  If the divisor is 0, we would expect the return to be INF (about 1E38 in floats), not
 * 1E30. This is a hack so that we can find a valid mx+b form for a vertical line, within
 * the range of numbers that floats give us. For p1 and p2 (limits of a scanline that the
 * triangle is within) to be found correctly when the triangle has a vertical line, b must
 * be the data's width-resolution times greater than m. m must also be "approching" infinitely
 * greater than the data's height-resolution to give the appearance of a straight vertical line.
 * The expected data resolution is around 100x100 so 1E30 fits both criteria.
 */
#define DIVINF(a,b)  ((b) == 0.0f ? 1E30f : ((a)/(b)))
// TODO: Interpolate vertex colours in the software renderer and modulate the texture when present.
// TODO: Use a consistent edge rule so adjacent triangles never blend a shared edge twice.
void WithBones_Sprite_Mesh_renderToData(WithBones_Sprite_Mesh* self, float* data, WithBones_Size size, WithBones_Texture* texture) {
	//CFAbsoluteTime time = CFAbsoluteTimeGetCurrent();


	for (int i=0; i<size.width; i++)
		for (int j=0; j<size.height; j++) {
			int dataIndex = (i*(int)size.height + j)*4;
			data[dataIndex+0] = 0.0f;
			data[dataIndex+1] = 0.0f;
			data[dataIndex+2] = 0.0f;
			data[dataIndex+3] = 0.0f;
		}


	float scale = size.height;
	unsigned char* texData = NULL;
	if (texture != NULL) texData = (unsigned char*)WithBones_Texture_getData(texture);

	for (int elem=0; elem<self->currentArrayIndex; elem+=3) {
		int vertIndex = 3*elem;
		int vTexIndex = 2*elem;
		float x1 = (scale*self->vertexArray[vertIndex]);
		float y1 = (scale*self->vertexArray[vertIndex+1]);
		float x2 = (scale*self->vertexArray[vertIndex+3]);
		float y2 = (scale*self->vertexArray[vertIndex+4]);
		float x3 = (scale*self->vertexArray[vertIndex+6]);
		float y3 = (scale*self->vertexArray[vertIndex+7]);
		float u1 = self->texArray[vTexIndex];
		float v1 = self->texArray[vTexIndex+1];
		float u2 = self->texArray[vTexIndex+2];
		float v2 = self->texArray[vTexIndex+3];
		float u3 = self->texArray[vTexIndex+4];
		float v3 = self->texArray[vTexIndex+5];


		//    v1
		// v2
		//      v3
		//
		//
		// y=mx+b
		// x=(y-b)/m
		// b=y-mx

		if (y2>y1) {float t=y1; y1=y2; y2=t; t=x1; x1=x2; x2=t; t=u1; u1=u2; u2=t; t=v1; v1=v2; v2=t;}
		if (y3>y1) {float t=y1; y1=y3; y3=t; t=x1; x1=x3; x3=t; t=u1; u1=u3; u3=t; t=v1; v1=v3; v3=t;}
		if (y3>y2) {float t=y2; y2=y3; y3=t; t=x2; x2=x3; x3=t; t=u3; u3=u2; u2=t; t=v3; v3=v2; v2=t;}


		float m12 = DIVINF(y1-y2,x1-x2);
		float m13 = DIVINF(y1-y3,x1-x3);
		float m23 = DIVINF(y3-y2,x3-x2);
		float b12 = y1-m12*x1;
		float b13 = y1-m13*x1;
		float b23 = y2-m23*x2;

		float mu12 = DIVINF(y1-y2,u1-u2);
		float mv12 = DIVINF(y1-y2,v1-v2);
		float mu13 = DIVINF(y1-y3,u1-u3);
		float mv13 = DIVINF(y1-y3,v1-v3);
		float mu23 = DIVINF(y3-y2,u3-u2);
		float mv23 = DIVINF(y3-y2,v3-v2);
		float bu12 = y1-mu12*u1;
		float bv12 = y1-mv12*v1;
		float bu13 = y1-mu13*u1;
		float bv13 = y1-mv13*v1;
		float bu23 = y2-mu23*u2;
		float bv23 = y2-mv23*v2;

		float line;
		// A flat top starts on the lower pair of edges. A horizontal
		// triangle has no area and no usable edge slope.
		if (y1 == y3) continue;
		for (line=y1; y1>y2 && line>=y2; line--) {
			int p1 = (int)((line-b12)/m12);
			int p2 = (int)((line-b13)/m13);
			float pu1 = (line-bu12)/mu12;
			float pv1 = (line-bv12)/mv12;
			float pu2 = (line-bu13)/mu13;
			float pv2 = (line-bv13)/mv13;
			int start, end;
			float u,v,uDelta,vDelta;
			float span = p1 == p2 ? 1 : abs(p2-p1);
			if (p2>p1) {start=p1; end=p2; u=pu1; v=pv1; uDelta=(pu2-pu1)/span; vDelta=(pv2-pv1)/span;}
			else {start=p2; end=p1; u=pu2; v=pv2; uDelta=(pu1-pu2)/span; vDelta=(pv1-pv2)/span;}
			if (line>=size.height || line<0)
				continue;
			if (end >= size.width) end = (int)size.width-1;
			if (start < 0) { u -= start*uDelta; v -= start*vDelta; start = 0; }
			for (int point = start; point<=end; point++) {
				int index = ((int)line+(int)size.height*(int)point)*4;
				if (texture != NULL) {
					WithBones_Size texSize = WithBones_Texture_size(texture);
					int texUindex = u > 0 ? (int)(u*texSize.width) : 0;
					int texVindex = v > 0 ? (int)(v*texSize.height) : 0;
					texUindex = texUindex>=texSize.width?texSize.width-1:texUindex;
					texVindex = texVindex>=texSize.height?texSize.height-1:texVindex;
					int imageIndex = 4*(texVindex*(int)texSize.width + texUindex);

					float alpha = (float)texData[imageIndex+3]/255.0f;
					data[index+0] += alpha*(float)texData[imageIndex]/255.0f;
					data[index+1] += alpha*(float)texData[imageIndex+1]/255.0f;
					data[index+2] += alpha*(float)texData[imageIndex+2]/255.0f;
					data[index+3] += alpha;
				}
				else {
					data[index+0] = 1.0f;
					data[index+1] = 1.0f;
					data[index+2] = 1.0f;
					data[index+3] = 1.0f;
				}
				u+=uDelta;
				v+=vDelta;
			}
		}
		for (; line>=y3; line--) {
			int p1 = (int)((line-b23)/m23);
			int p2 = (int)((line-b13)/m13);
			float pu1 = (line-bu23)/mu23;
			float pv1 = (line-bv23)/mv23;
			float pu2 = (line-bu13)/mu13;
			float pv2 = (line-bv13)/mv13;
			int start, end;
			float u,v,uDelta,vDelta;
			float span = p1 == p2 ? 1 : abs(p2-p1);
			if (p2>p1) {start=p1; end=p2; u=pu1; v=pv1; uDelta=(pu2-pu1)/span; vDelta=(pv2-pv1)/span;}
			else {start=p2; end=p1; u=pu2; v=pv2; uDelta=(pu1-pu2)/span; vDelta=(pv1-pv2)/span;}
			if (line>=size.height || line<0)
				continue;
			if (end >= size.width) end = (int)size.width-1;
			if (start < 0) { u -= start*uDelta; v -= start*vDelta; start = 0; }
			for (int point = start; point<=end; point++) {
				int index = ((int)line+(int)size.height*(int)point)*4;
				if (texture != NULL) {
					WithBones_Size texSize = WithBones_Texture_size(texture);
					int texUindex = u > 0 ? (int)(u*texSize.width) : 0;
					int texVindex = v > 0 ? (int)(v*texSize.height) : 0;
					texUindex = texUindex>=texSize.width?texSize.width-1:texUindex;
					texVindex = texVindex>=texSize.height?texSize.height-1:texVindex;
					int imageIndex = 4*(texVindex*(int)texSize.width + texUindex);

					float alpha = (float)texData[imageIndex+3]/255.0f;
					data[index+0] += alpha*(float)texData[imageIndex]/255.0f;
					data[index+1] += alpha*(float)texData[imageIndex+1]/255.0f;
					data[index+2] += alpha*(float)texData[imageIndex+2]/255.0f;
					data[index+3] += alpha;
				}
				else {
					data[index+0] = 1.0f;
					data[index+1] = 1.0f;
					data[index+2] = 1.0f;
					data[index+3] = 1.0f;
				}
				u+=uDelta;
				v+=vDelta;
			}
		}
    }
}

void WithBones_Sprite_Mesh_addTextureWithRect(WithBones_Sprite_Mesh* self, WithBones_Texture* texture, WithBones_Rect rect) {
	WithBones_Size texScale = WithBones_Texture_scale(texture);
    GLfloat coordinates[] = {
		0.0f,               texScale.height,
		texScale.width,	texScale.height,
		0.0f,               0.0f,
		0.0f,               0.0f,
		texScale.width,	texScale.height,
		texScale.width,	0.0f };

	GLfloat vertices[] = {
		rect.origin.x,							rect.origin.y,							0.0,
		rect.origin.x + rect.size.width,	rect.origin.y,							0.0,
		rect.origin.x,							rect.origin.y + rect.size.height,	0.0,
		rect.origin.x,							rect.origin.y + rect.size.height,	0.0,
		rect.origin.x + rect.size.width,	rect.origin.y,							0.0,
		rect.origin.x + rect.size.width,	rect.origin.y + rect.size.height,	0.0 };

	GLfloat currentColour[4];
	glGetFloatv(GL_CURRENT_COLOR, currentColour);
	GLfloat colours[] = {
		currentColour[0], currentColour[1], currentColour[2], currentColour[3],
		currentColour[0], currentColour[1], currentColour[2], currentColour[3],
		currentColour[0], currentColour[1], currentColour[2], currentColour[3],
		currentColour[0], currentColour[1], currentColour[2], currentColour[3],
		currentColour[0], currentColour[1], currentColour[2], currentColour[3],
		currentColour[0], currentColour[1], currentColour[2], currentColour[3] };

    WithBones_Sprite_Mesh_addVertices(self, vertices, coordinates, colours, 6);
}
