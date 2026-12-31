// See assets.h.
//
// Each #embed becomes the bytes of a file when this is compiled. They are in a file of their
// own so that changing anything else does not compile them again.

#include "assets.h"

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../vendor/stb/stb_image.h"
#pragma GCC diagnostic pop

static const unsigned char skin[] = {
#embed "assets/skin.png"
};
static const unsigned char text_font[] = {
#embed "assets/FiraSans-Medium.ttf"
};
static const unsigned char brand_font[] = {
#embed "../viewer/assets/TitanOne-Regular.ttf"
};
static const char example[] = {
#embed "../samples/bonecurl_simple.json"
    , 0};
static const unsigned char example_picture[] = {
#embed "../samples/bonecurl_simple.png"
};

const asset_t asset_skin = {skin, sizeof(skin)};
const asset_t asset_text_font = {text_font, sizeof(text_font)};
const asset_t asset_brand_font = {brand_font, sizeof(brand_font)};
const asset_t asset_example = {example, sizeof(example)};
const asset_t asset_example_picture = {example_picture, sizeof(example_picture)};

unsigned char* asset_read_picture(const asset_t* self, wb_image_t* image)
{
  unsigned char* pixels =
      stbi_load_from_memory(self->bytes, self->size, &image->width, &image->height, NULL, 4);
  image->pixels = pixels;
  return pixels;
}
