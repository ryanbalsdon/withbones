// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#include <withbones/texture.h>
#include "opengl.h"
#include "SOIL.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <unistd.h>
#endif

struct wb_texture {
  unsigned int id;
  unsigned char* pixels;
  int width, height;
};

wb_texture_t* wb_texture_alloc(void) { return calloc(1, sizeof(wb_texture_t)); }

static void clear(wb_texture_t* self)
{
  if (self->id) glDeleteTextures(1, &self->id);
  free(self->pixels);
  *self = (wb_texture_t){0};
}

wb_texture_t* wb_texture_free(wb_texture_t* self)
{
  clear(self);
  free(self);
  return NULL;
}

unsigned int wb_texture_get_id(const wb_texture_t* self) { return self ? self->id : 0; }

wb_image_t wb_texture_get_image(const wb_texture_t* self)
{
  return self ? (wb_image_t){self->pixels, self->width, self->height} : (wb_image_t){0};
}

// On a Mac or iPhone, a file that is not at the path may be inside the app.
static void find_file(const char* filename, char* path, size_t size)
{
  snprintf(path, size, "%s", filename);
#ifdef __APPLE__
  if (access(filename, R_OK) == 0) return;
  CFStringRef name = CFStringCreateWithCString(NULL, filename, kCFStringEncodingUTF8);
  CFBundleRef bundle = CFBundleGetMainBundle();
  CFURLRef url = name && bundle ? CFBundleCopyResourceURL(bundle, name, NULL, NULL) : NULL;
  if (url) CFURLGetFileSystemRepresentation(url, true, (UInt8*)path, size);
  if (url) CFRelease(url);
  if (name) CFRelease(name);
#endif
}

void wb_texture_load(wb_texture_t* self, const char* filename)
{
  clear(self);
  char path[1024];
  find_file(filename, path, sizeof(path));
  int channels;
  self->pixels = SOIL_load_image(path, &self->width, &self->height, &channels, SOIL_LOAD_RGBA);
  if (!self->pixels)
  {
    printf("Error loading texture: %s. Reason: %s\n", filename, SOIL_last_result());
    clear(self);
    return;
  }
  self->id = SOIL_create_OGL_texture(self->pixels, self->width, self->height, 4, 0, SOIL_FLAG_MULTIPLY_ALPHA);
}

void wb_texture_load_image(wb_texture_t* self, wb_image_t image)
{
  clear(self);
  if (!image.pixels || image.width <= 0 || image.height <= 0) return;
  size_t bytes = (size_t)image.width * image.height * 4;
  unsigned char* pixels = malloc(bytes);
  if (!pixels) return;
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
}
