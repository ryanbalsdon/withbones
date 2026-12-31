// See load.h.

#include "load.h"
#include "file.h"
#include <withbones/edit.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

wb_sprite_t* load_sprite(const char* path)
{
  char* text = file_read(path);
  if (text == NULL)
  {
    fprintf(stderr, "%s: cannot read this file\n", path);
    return NULL;
  }
  wb_sprite_t* sprite = wb_sprite_alloc();
  if (sprite != NULL && wb_sprite_load(sprite, text) == NULL)
  {
    fprintf(stderr, "%s: %s\n", path, wb_sprite_get_load_error(sprite));
    sprite = wb_sprite_free(sprite);
  }
  free(text);
  return sprite;
}

bool load_find_image(char* found, size_t size, const wb_sprite_t* sprite, const char* path)
{
  const char* file = wb_sprite_get_image_file(sprite);
  if (file == NULL)
    fprintf(stderr, "%s: its \"image\" has no \"file\", so give an image after it\n", path);
  else if (!file_beside(found, size, path, file))
    fprintf(stderr, "%s: the path of its image is too long\n", path);
  else
    return true;
  return false;
}

bool load_has_animation(const wb_sprite_t* sprite, const char* name)
{
  int count = wb_sprite_animation_count(sprite);
  for (int i = 0; i < count; i++)
  {
    if (strcmp(wb_sprite_animation_name(sprite, i), name) == 0) return true;
  }
  fprintf(stderr, "There is no animation \"%s\". ", name);
  if (count == 0) fprintf(stderr, "This sprite has none.");
  for (int i = 0; i < count; i++)
    fprintf(stderr, "%s\"%s\"", i == 0 ? "This sprite has " : ", ", wb_sprite_animation_name(sprite, i));
  fprintf(stderr, "\n");
  return false;
}

bool load_find_bounds(wb_sprite_t* sprite, wb_rect_t* bounds)
{
  wb_sprite_reset_animation_selection(sprite, NULL);
  wb_sprite_render_to_mesh(sprite); // puts the layers in their places
  float left = INFINITY, bottom = INFINITY, right = -INFINITY, top = -INFINITY;
  for (int i = 0; i < wb_sprite_layer_count(sprite); i++)
  {
    const wb_layer_t* layer = wb_sprite_layer_at(sprite, i);
    if (wb_layer_is_hidden(layer) || !wb_layer_has_picture(layer)) continue;
    wb_point_t corners[4];
    wb_sprite_get_outline(sprite, i, corners);
    for (int j = 0; j < 4; j++)
    {
      left = fminf(left, corners[j].x);
      right = fmaxf(right, corners[j].x);
      bottom = fminf(bottom, corners[j].y);
      top = fmaxf(top, corners[j].y);
    }
  }
  *bounds = wb_rect(left, bottom, right - left, top - bottom);
  float longest = fmaxf(bounds->size.width, bounds->size.height);
  if (!isfinite(longest) || longest <= 0)
  {
    fprintf(stderr, "There is nothing to draw. Is every layer hidden, or without a size?\n");
    return false;
  }
  const wb_size_t image = wb_sprite_get_image_size(sprite), frame = wb_sprite_get_frame_size(sprite);
  if (frame.width <= 0) return true;
  // It hangs from the upper left corner of the image, which is 1 wide at a scale of 1.
  const float pixel = wb_sprite_get_scale(sprite) / image.width;
  *bounds = wb_rect(0, (image.height - frame.height) * pixel, frame.width * pixel, frame.height * pixel);
  return true;
}
