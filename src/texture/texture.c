// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// A texture is an image that OpenGL can draw. wb_texture_load reads one from a file and
// wb_texture_load_image copies one from memory. Both keep the pixels as well, because
// stamps and collisions need to look at them.

#include <withbones/texture.h>
#include "opengl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <unistd.h>
#endif

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_FAILURE_USERMSG // says what is wrong in words that more people know
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../vendor/stb/stb_image.h"
#pragma GCC diagnostic pop

struct wb_texture {
  unsigned int id;       // OpenGL's name for it, or 0 if nothing is loaded
  unsigned char* pixels; // RGBA from the top row down, with separate alpha
  int width, height;
};

static void unload(wb_texture_t* self);
static void find_file(const char* filename, char* path, size_t size);

// ---- Create and free ----

wb_texture_t* wb_texture_alloc(void)
{
  return calloc(1, sizeof(wb_texture_t));
}

wb_texture_t* wb_texture_free(wb_texture_t* self)
{
  if (self == NULL) return NULL;
  unload(self);
  free(self);
  return NULL;
}

// ---- Load ----

bool wb_texture_load(wb_texture_t* self, const char* filename)
{
  unload(self);
  char path[1024];
  find_file(filename, path, sizeof(path));
  int width, height, channels;
  unsigned char* pixels = stbi_load(path, &width, &height, &channels, 4);
  if (pixels == NULL)
  {
    fprintf(stderr, "%s: cannot read this image: %s\n", filename, stbi_failure_reason());
    return false;
  }
  bool worked = wb_texture_load_image(self, (wb_image_t){pixels, width, height});
  stbi_image_free(pixels);
  return worked;
}

bool wb_texture_load_image(wb_texture_t* self, wb_image_t image)
{
  unload(self);
  if (image.pixels == NULL || image.width <= 0 || image.height <= 0) return false;
  size_t bytes = (size_t)image.width * image.height * 4;
  unsigned char* pixels = malloc(bytes);
  if (pixels == NULL) return false;
  // OpenGL wants colours multiplied by alpha, but wb_texture_get_image returns them separate.
  for (size_t i = 0; i < bytes; ++i)
    pixels[i] = i % 4 == 3 ? image.pixels[i] : (image.pixels[i] * image.pixels[i | 3] + 127) / 255;

  int bound = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
  glGenTextures(1, &self->id);
  glBindTexture(GL_TEXTURE_2D, self->id);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
  glBindTexture(GL_TEXTURE_2D, bound);

  self->pixels = memcpy(pixels, image.pixels, bytes);
  self->width = image.width;
  self->height = image.height;
  return true;
}

// ---- Read ----

unsigned int wb_texture_get_id(const wb_texture_t* self)
{
  return self != NULL ? self->id : 0;
}

wb_image_t wb_texture_get_image(const wb_texture_t* self)
{
  if (self == NULL) return (wb_image_t){0};
  return (wb_image_t){self->pixels, self->width, self->height};
}

// ---- Helpers ----

static void unload(wb_texture_t* self)
{
  if (self->id != 0) glDeleteTextures(1, &self->id);
  free(self->pixels);
  *self = (wb_texture_t){0};
}

// On a Mac or iPhone, a file that is not at the path may be inside the app.
static void find_file(const char* filename, char* path, size_t size)
{
  snprintf(path, size, "%s", filename);
#ifdef __APPLE__
  if (access(filename, R_OK) == 0) return;
  CFStringRef name = CFStringCreateWithCString(NULL, filename, kCFStringEncodingUTF8);
  CFBundleRef bundle = CFBundleGetMainBundle();
  CFURLRef url = name != NULL && bundle != NULL ? CFBundleCopyResourceURL(bundle, name, NULL, NULL) : NULL;
  if (url != NULL) CFURLGetFileSystemRepresentation(url, true, (UInt8*)path, size);
  if (url != NULL) CFRelease(url);
  if (name != NULL) CFRelease(name);
#endif
}
