// See info.h.

#include "info.h"
#include <withbones/edit.h>
#include <stdio.h>

static void print_animation(wb_sprite_t* sprite, const char* name);
static void print_layers(const wb_sprite_t* sprite, int parent, int depth);
static bool has_picture(const wb_layer_t* layer);
static const char* plural(int count);

void info_print(wb_sprite_t* sprite, const char* path)
{
  int layers = wb_sprite_layer_count(sprite), animations = wb_sprite_animation_count(sprite);
  printf("%s is a valid sprite\n", path);
  printf("scale %g, %d layer%s, %d animation%s\n", wb_sprite_get_scale(sprite), layers, plural(layers),
         animations, plural(animations));

  printf("\nanimations%s\n", animations == 0 ? ": none" : "");
  for (int i = 0; i < animations; i++)
    print_animation(sprite, wb_sprite_animation_name(sprite, i));

  printf("\nlayers%s\n", layers == 0 ? ": none" : "");
  print_layers(sprite, WB_NO_LAYER, 1);
}

static void print_animation(wb_sprite_t* sprite, const char* name)
{
  int keyframes = 0, moving = 0;
  for (int i = 0; i < wb_sprite_layer_count(sprite); i++)
  {
    int count = wb_sprite_keyframe_count(sprite, name, i);
    keyframes += count;
    if (count > 0) moving++;
  }
  printf("  %s: %g s, %s, %d keyframe%s in %d layer%s\n", name, wb_sprite_get_animation_length(sprite, name),
         wb_sprite_is_animation_looping(sprite, name) ? "loops" : "plays once", keyframes, plural(keyframes),
         moving, plural(moving));
}

// Prints the layers with this parent, and everything below them.
static void print_layers(const wb_sprite_t* sprite, int parent, int depth)
{
  for (int i = 0; i < wb_sprite_layer_count(sprite); i++)
  {
    const wb_layer_t* layer = wb_sprite_layer_at(sprite, i);
    if (wb_layer_get_parent(layer) != parent) continue;
    printf("%*s%s", depth * 2, "", wb_layer_get_name(layer));
    if (wb_layer_is_hidden(layer)) printf(" (hidden)");
    if (!has_picture(layer)) printf(" (no picture)");
    printf("\n");
    print_layers(sprite, i, depth + 1);
  }
}

// Whether its corners are in different places in the image.
static bool has_picture(const wb_layer_t* layer)
{
  const wb_uv_t first = wb_layer_get_corner(layer, 0).uv;
  for (int i = 1; i < 4; i++)
  {
    const wb_uv_t uv = wb_layer_get_corner(layer, i).uv;
    if (uv.u != first.u || uv.v != first.v) return true;
  }
  return false;
}

static const char* plural(int count)
{
  return count == 1 ? "" : "s";
}
