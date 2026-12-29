#ifndef EDITOR_ASSETS_H
#define EDITOR_ASSETS_H

// The files that are built into the editor, so that it needs nothing beside it.

#include <withbones/texture.h>
#include <stddef.h>

typedef struct {
  const void* bytes;
  size_t size;
} asset_t;

extern const asset_t asset_skin; // a PNG with the editor's own art
extern const asset_t asset_text_font, asset_brand_font;
extern const asset_t asset_dino; // an example sprite, as text that ends with a zero
extern const asset_t asset_dino_picture;

// Returns the pixels of a PNG, for the caller to free, and describes them in the image. NULL
// if memory runs out.
unsigned char* asset_read_picture(const asset_t* self, wb_image_t* image);

#endif
