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

#include "stdlib.h"
#include "stdio.h"
#include "string.h"
#include "ObjCTypes.h"
#include "WithBones_Texture.h"
#include "FileTools.h"
#include "OpenGLHelperFunctions.h"
#include "SOIL.h"
#include "../internal/WithBones_Storage.h"

struct WithBones_Texture{
    float imageScalarX;
    float imageScalarY;
    int imageWidth;
    int imageHeight;
    unsigned int textureID;     //openGL texture ID of this texture
    WithBones_Size size;                //size (in pixels) of the texture

    char* filename;

    void* data;                 //image data. By default, this is erased but it's used by other systems like the particle stamps.

};

void WithBones_Texture_loadImageData(WithBones_Texture* self);
void WithBones_Texture_loadGLTextureData(WithBones_Texture* self, const char* textureFileName, int keepData);
void WithBones_Texture_loadImgFile(WithBones_Texture* self, const char* imgFileName);

WithBones_Texture* WithBones_Texture_alloc(void) {
    return calloc(1, sizeof(WithBones_Texture));
}
WithBones_Texture* WithBones_Texture_reset(WithBones_Texture* self) {
    if (self->textureID != 0)
        glDeleteTextures(1, &self->textureID);
    if (self->data != NULL)
        free (self->data);

    self->imageScalarX = 0.0f;
    self->imageScalarY = 0.0f;
    self->textureID = 0;
    self->imageWidth = 0;
    self->imageHeight = 0;
    self->size = WithBones_Size_Make(0.0f, 0.0f);
    self->data = NULL;
    free(self->filename);
    self->filename = NULL;

    return self;
}
WithBones_Texture* WithBones_Texture_free(WithBones_Texture* self) {
    WithBones_Texture_reset(self);
    free(self);
    return NULL;
}

unsigned int WithBones_Texture_getID(const WithBones_Texture* self) {
    return self ? self->textureID : 0;
}

WithBones_Size WithBones_Texture_size(WithBones_Texture* self) {
    if (self == NULL)
        return WithBones_Size_Make(0.0f, 0.0f);
    return WithBones_Size_Make(self->imageWidth,self->imageHeight);
}
WithBones_Size WithBones_Texture_scale(WithBones_Texture* self) {
    if (self == NULL)
        return WithBones_Size_Make(0.0f, 0.0f);
    return WithBones_Size_Make(self->imageScalarX,self->imageScalarY);
}

void* WithBones_Texture_getData(WithBones_Texture* self) {
	//NSLog(@"Requesting data from %@", fileName);
	if (self->data == NULL && self->filename && *self->filename) {
		//NSLog(@"Reallocating data for %@", fileName);
        WithBones_Texture_loadImageData(self);
	}
	return self->data;
}

WithBones_Image WithBones_Texture_getImage(WithBones_Texture* self) {
    if (self == NULL) return (WithBones_Image){0};
    const unsigned char* pixels = WithBones_Texture_getData(self);
    return (WithBones_Image){pixels, self->imageWidth, self->imageHeight};
}

void WithBones_Texture_loadData(WithBones_Texture* self, const char* textureFileName, int keepData) {
    WithBones_Texture_reset(self);

    if (ftTestForExtension(textureFileName, "png"))
        WithBones_Texture_loadGLTextureData(self, textureFileName, keepData);
    else if (ftTestForExtension(textureFileName, "jpg"))
        WithBones_Texture_loadGLTextureData(self, textureFileName, keepData);
    else if (ftTestForExtension(textureFileName, "image"))
        WithBones_Texture_loadImgFile(self, textureFileName);
    else printf("Bad Texture Type: %s\n", textureFileName);
}

void WithBones_Texture_load(WithBones_Texture* self, const char* textureFileName) {
    WithBones_Texture_loadData(self, textureFileName, YES);
}

void WithBones_Texture_loadImgFile(WithBones_Texture* self, const char* imgFileName) {
    char path[512];
    char line[256];
    ftGetFilePath(imgFileName, path);
    //if (path[0] == 0)
    //    return;
    FILE* imageFile = fopen(path,"r");
    if (!imageFile) {
        printf("Failed to load image file: %s", path);
        return;
    }

    if (!fgets(line, sizeof(line), imageFile) || strncmp(line, "#IMG1", 5) != 0) {
        fclose(imageFile);
        return;
    }

    char filename[512] = {0};
    float fileWidth = 0.0f;
    float fileHeight = 0.0f;
    int keepData = NO;

    while (fgets(line, 256, imageFile)) {
        line[strcspn(line, "\r\n")] = 0;
        char* command = line;
        char* setting = strchr(line, '=');
        if (setting) {
            setting[0] = '\0';
            setting++;
        }

        while (command[0] == ' ')  command++;
        if (strchr(command, ' '))  strchr(command, ' ')[0] = 0;
        if (setting) {
            while (setting[0] == ' ') setting++;
            if (strchr(setting, ' ')) strchr(setting, ' ')[0] = 0;
        }

        if (strcmp(command, "file") == 0) {
            if (setting) strcpy(filename, setting);
        }
        else if (strcmp(command, "width") == 0) {
            if (setting) fileWidth = (float)atof(setting);
        }
        else if (strcmp(command, "height") == 0) {
            if (setting) fileHeight = (float)atof(setting);
        }
        else if (strcmp(command, "keepdata") == 0) {
            keepData = YES;
        }
        else printf("Image File Unknown Command: %s\n", line);
    }

    fclose(imageFile);
    if (!filename[0]) return;
    WithBones_Texture_loadGLTextureData(self, filename, keepData);
    if (fileWidth > 0.0f) {
        self->size.width = fileWidth;
    }
    if (fileHeight > 0.0f) {
        self->size.height = fileHeight;
    }

}

void WithBones_Texture_loadImageData(WithBones_Texture* self) {
    int channels;
    char realpath[1024];
    int height, width;
    ftGetFilePath(self->filename, realpath);
    self->data = SOIL_load_image(realpath, &width, &height, &channels, SOIL_LOAD_RGBA);
	if (self->data == nil) {
        printf("Error loading texture: %s. Reason: %s\n", self->filename, SOIL_last_result());
        return;
    }

    self->imageHeight = height;
    self->imageWidth = width;
    self->size = WithBones_Size_Make((float)self->imageWidth, (float)self->imageHeight);
    self->imageScalarX = 1.0f;
	self->imageScalarY = 1.0f;
}

void WithBones_Texture_loadGLTextureData(WithBones_Texture* self, const char* textureFileName, int keepData) {
    printf("Loading texture resource from disk: %s\n", textureFileName);
    float time1 = GetAbsoluteTime();

    if (!wb_setString(&self->filename, textureFileName)) return;

    WithBones_Texture_loadImageData(self);

    if (!self->data) return;
    self->textureID = SOIL_create_OGL_texture((unsigned char*)self->data, self->imageWidth, self->imageHeight, 4, 0, SOIL_FLAG_MULTIPLY_ALPHA);

    float time2 = GetAbsoluteTime();
	printf("Time taken to load resource: %f\n", time2-time1);
	printf("Resource Name: %d\n", self->textureID);
}

void WithBones_Texture_loadImage(WithBones_Texture* self, WithBones_Image image) {
    WithBones_Texture_reset(self);
    if (!image.pixels || image.width <= 0 || image.height <= 0) return;
    size_t bytes = (size_t)image.width * image.height * 4;
    unsigned char* pixels = malloc(bytes);
    if (!pixels) return;
    // OpenGL wants colours multiplied by alpha, but getImage returns them separate.
    for (size_t i = 0; i < bytes; ++i)
        pixels[i] = i % 4 == 3 ? image.pixels[i] : (image.pixels[i] * image.pixels[i | 3] + 127) / 255;

    int bound = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    glGenTextures(1, &self->textureID);
    glBindTexture(GL_TEXTURE_2D, self->textureID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glBindTexture(GL_TEXTURE_2D, bound);

    memcpy(pixels, image.pixels, bytes);
    self->data = pixels;
    self->imageWidth = image.width;
    self->imageHeight = image.height;
    self->size = WithBones_Size_Make((float)image.width, (float)image.height);
    self->imageScalarX = 1.0f;
    self->imageScalarY = 1.0f;
}

void WithBones_Texture_render(WithBones_Texture* self) {
    //printf("WithBones_Texture_render\n");
    WithBones_Texture_renderAtPoint(self, WithBones_Point_Make(0.0f, 0.0f));
}

void WithBones_Texture_renderWithWidth(WithBones_Texture* self, float pixels) {
    //printf("WithBones_Texture_renderWithWidth %f\n", pixels);
    WithBones_Texture_renderAtPointWithWidth(self, pixels, WithBones_Point_Make(0.0f, 0.0f));
}

void WithBones_Texture_renderAtPointWithWidth(WithBones_Texture* self, float width, WithBones_Point point) {
    //printf("WithBones_Texture_renderAtPointWithWidth %f (%f, %f)\n", width, point.x, point.y);
    float heightOverWidth = ((GLfloat)self->imageHeight * self->imageScalarY) / ((GLfloat)self->imageWidth  * self->imageScalarX);
    float height = width*heightOverWidth;
    WithBones_Rect TextureRect = WithBones_Rect_Make(point.x - width/2.0f,
									point.y - height/2.0f,
									width, height);
    WithBones_Texture_renderWithRect(self, TextureRect);
}

void WithBones_Texture_renderAtPoint(WithBones_Texture* self, WithBones_Point point) {
    //printf("WithBones_Texture_renderAtPoint (%f, %f)\n", point.x, point.y);
	WithBones_Rect TextureRect = WithBones_Rect_Make(point.x - self->size.width/2.0f,
									point.y - self->size.height/2.0f,
									self->size.width, self->size.height);
    WithBones_Texture_renderWithRect(self, TextureRect);
}

void WithBones_Texture_renderWithRect(WithBones_Texture* self, WithBones_Rect rect) {
    //printf("WithBones_Texture_renderWithRect [(%f, %f), (%f, %f)]\n", rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
	WithBones_Rect AtlasRect = WithBones_Rect_Make(0.0f, 0.0f, 1.0f, 1.0f);
    WithBones_Texture_renderWithAtlasRect(self, rect, AtlasRect);

}

void WithBones_Texture_renderWithAtlasRect(WithBones_Texture* self, WithBones_Rect vertRect, WithBones_Rect texRect) {
    //printf("WithBones_Texture_renderWithAtlasRect [(%f, %f), (%f, %f)] [(%f, %f), (%f, %f)]\n", vertRect.origin.x, vertRect.origin.y, vertRect.size.width, vertRect.size.height, texRect.origin.x, texRect.origin.y, texRect.size.width, texRect.size.height);
	GLfloat coordinates[] = {
		texRect.origin.x*self->imageScalarX,						(texRect.origin.y + texRect.size.height)*self->imageScalarY,
		(texRect.origin.x + texRect.size.width)*self->imageScalarX,	(texRect.origin.y + texRect.size.height)*self->imageScalarY,
		texRect.origin.x*self->imageScalarX,						texRect.origin.y*self->imageScalarY,
		(texRect.origin.x + texRect.size.width)*self->imageScalarX,	texRect.origin.y*self->imageScalarY };

	GLfloat vertices[] = {
		vertRect.origin.x,							vertRect.origin.y,							0.0,
		vertRect.origin.x + vertRect.size.width,	vertRect.origin.y,							0.0,
		vertRect.origin.x,							vertRect.origin.y + vertRect.size.height,	0.0,
		vertRect.origin.x + vertRect.size.width,	vertRect.origin.y + vertRect.size.height,	0.0 };

	int currentTexture = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &currentTexture);
	if (currentTexture != self->textureID)
		glBindTexture(GL_TEXTURE_2D, self->textureID);
	glVertexPointer(3, GL_FLOAT, 0, vertices);
	glTexCoordPointer(2, GL_FLOAT, 0, coordinates);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
