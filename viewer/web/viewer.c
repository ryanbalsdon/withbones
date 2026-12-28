// shared/interface.c, exported for view.js to draw.
//
// view.js calls the simplest functions there directly. They are listed in the
// Makefile. These wrap the rest, because JavaScript cannot read a C struct.

#include "../shared/interface.h"
#include <emscripten.h>
#include <stdlib.h>

#define EXPORT EMSCRIPTEN_KEEPALIVE

EXPORT void* new_buffer(int size)
{
  return malloc(size);
}

EXPORT int start(const char* json, const void* ttf)
{
  return start_interface(json, ttf, "WebGL");
}

EXPORT void set_skin_pixels(const unsigned char* pixels, int width, int height)
{
  set_skin((wb_image_t){pixels, width, height});
}

EXPORT float view_left(void)
{
  return visible_rect().origin.x;
}

EXPORT float view_bottom(void)
{
  return visible_rect().origin.y;
}

EXPORT float view_width(void)
{
  return visible_rect().size.width;
}

EXPORT float view_height(void)
{
  return visible_rect().size.height;
}

static picture_t pictures[MAX_PICTURES];
EXPORT int next_frame(float delta)
{
  advance_interface(delta);
  return build_pictures(pictures);
}

EXPORT int corner_count(int i)
{
  return wb_mesh_vertex_count(pictures[i].mesh);
}

EXPORT const wb_vertex_t* positions(int i)
{
  return wb_mesh_get_positions(pictures[i].mesh);
}

EXPORT const wb_uv_t* uvs(int i)
{
  return wb_mesh_get_uvs(pictures[i].mesh);
}

EXPORT const wb_colour_t* colours(int i)
{
  return wb_mesh_get_colours(pictures[i].mesh);
}

EXPORT float offset_x(int i)
{
  return pictures[i].offset.x;
}

EXPORT float offset_y(int i)
{
  return pictures[i].offset.y;
}

EXPORT int picture_image(int i)
{
  return pictures[i].image;
}

EXPORT int image_count(void)
{
  return IMAGE_COUNT;
}

EXPORT const unsigned char* image_bytes(int image)
{
  return image_pixels(image).pixels;
}

EXPORT int image_width(int image)
{
  return image_pixels(image).width;
}

EXPORT int image_height(int image)
{
  return image_pixels(image).height;
}
