#ifndef WB_TEXTURE_H
#define WB_TEXTURE_H

#include <withbones/types.h>

// Borrowed RGBA bytes from the top row down, with separate alpha. This needs
// neither OpenGL nor a texture. NULL pixels mean plain white.
typedef struct {
  const unsigned char* pixels;
  int width, height;
} wb_image_t;

// An image that OpenGL can draw. Loading and freeing one need a current OpenGL context, unless the library
// was built with MESH_ONLY=1. Then it only keeps the pixels, and its id is 0.
typedef struct wb_texture wb_texture_t;

wb_texture_t* wb_texture_alloc(void);
wb_texture_t* wb_texture_free(wb_texture_t* self);

// These replace what was loaded before, and return whether it worked. If not, the texture
// is left empty.
//
// Loads a PNG or JPEG file.
bool wb_texture_load(wb_texture_t* self, const char* filename);
// Copies the pixels, for images made in memory such as a wb_font_t's.
bool wb_texture_load_image(wb_texture_t* self, wb_image_t image);

// These accept NULL, which gives 0 and an empty image.
unsigned int wb_texture_get_id(const wb_texture_t* self);
wb_image_t wb_texture_get_image(const wb_texture_t* self);

#endif
