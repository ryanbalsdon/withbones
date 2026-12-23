#ifndef WITHBONES_GLTexture_h
#define WITHBONES_GLTexture_h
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

/*
 WithBones_Texture
 Image Loading and Rendering

 This class provides loading and drawing tools for flat images. It's recommended
 to load and release these through the WithBones_TextureManager for caching and to
 eliminate duplicates.
*/

#include "ObjCTypes.h"
#define WITHBONES_TEXTURERESOLUTION_MAX 1024
#define WITHBONES_FILENAME_LENGTH 256

typedef struct WithBones_Texture WithBones_Texture;

// Borrowed RGBA bytes from the top row down, with separate alpha. This needs
// neither OpenGL nor a texture. NULL pixels mean plain white.
typedef struct {
    const unsigned char* pixels;
    int width, height;
} WithBones_Image;

WithBones_Texture* WithBones_Texture_alloc(void);
WithBones_Texture* WithBones_Texture_reset(WithBones_Texture* self);
WithBones_Texture* WithBones_Texture_free(WithBones_Texture* self);

//Init functions can load .png and .jpg. More might be supported by the APIs used.
//keepData saves the data array. This uses more memory so is off by default. The particle system
//requires this but will re-load if it isn't available.
//GLTex_InitWithImage loads a special .image file which has hard-coded settings for the texture.
void WithBones_Texture_load(WithBones_Texture* self, const char* textureFileName);
void WithBones_Texture_loadData(WithBones_Texture* self, const char* textureFileName, int keepData);

// Copies the pixels, for images made in memory such as a WithBones_Font's.
void WithBones_Texture_loadImage(WithBones_Texture* self, WithBones_Image image);

//Returns the data array. If the data array is null, it's first re-loaded.
unsigned int WithBones_Texture_getID(const WithBones_Texture* self);
void* WithBones_Texture_getData(WithBones_Texture* self);
WithBones_Image WithBones_Texture_getImage(WithBones_Texture* self);

WithBones_Size WithBones_Texture_size(WithBones_Texture* self);
WithBones_Size WithBones_Texture_scale(WithBones_Texture* self);

//Render functions
//Terminalogy:
// point -- center of the image
// atlas -- a rectangle specifying a smaller part of the texture to draw. Used when many smaller textures are combined into one
void WithBones_Texture_render(WithBones_Texture* self);
void WithBones_Texture_renderAtPoint(WithBones_Texture* self, WithBones_Point point);
void WithBones_Texture_renderWithRect(WithBones_Texture* self, WithBones_Rect rect);
void WithBones_Texture_renderWithAtlasRect(WithBones_Texture* self, WithBones_Rect vertRect, WithBones_Rect texRect);
void WithBones_Texture_renderWithWidth(WithBones_Texture* self, float width);
void WithBones_Texture_renderAtPointWithWidth(WithBones_Texture* self, float width, WithBones_Point point);


#endif
