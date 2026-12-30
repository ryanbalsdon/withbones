// See info.h.

#include "info.h"
#include <withbones/edit.h>
#include <limits.h>
#include <stdio.h>

static void print_animation(wb_sprite_t* sprite, const char* name);
static void print_layers(const wb_sprite_t* sprite, int parent, int depth);
static void print_drawing_order(const wb_sprite_t* sprite);
static int count_keyframes(const wb_sprite_t* sprite, const char* animation, int layer);
static bool is_drawn(const wb_layer_t* layer);
static const char* plural(int count);

void info_print(wb_sprite_t* sprite, const char* path)
{
  int layers = wb_sprite_layer_count(sprite), animations = wb_sprite_animation_count(sprite);
  printf("%s is a valid sprite\n", path);
  const char* file = wb_sprite_get_image_file(sprite);
  const wb_size_t size = wb_sprite_get_image_size(sprite);
  printf("image %s, %g by %g pixels\n", file != NULL ? file : "with no file", size.width, size.height);
  printf("scale %g, %d layer%s, %d animation%s\n", wb_sprite_get_scale(sprite), layers, plural(layers),
         animations, plural(animations));

  printf("\nanimations%s\n", animations == 0 ? ": none" : "");
  for (int i = 0; i < animations; i++)
    print_animation(sprite, wb_sprite_animation_name(sprite, i));

  printf("\nlayers%s\n", layers == 0 ? ": none" : "");
  print_layers(sprite, WB_NO_LAYER, 1);
  print_drawing_order(sprite);
}

static void print_animation(wb_sprite_t* sprite, const char* name)
{
  int keyframes = 0, moving = 0;
  for (int i = 0; i < wb_sprite_layer_count(sprite); i++)
  {
    int count = count_keyframes(sprite, name, i);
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
    if (!wb_layer_has_picture(layer)) printf(" (no picture)");
    if (wb_layer_get_alpha(layer) >= 0) printf(" (alpha %g)", wb_layer_get_alpha(layer));
    printf("\n");
    print_layers(sprite, i, depth + 1);
  }
}

// One line for each render order that a layer has, with the layers that share it.
static void print_drawing_order(const wb_sprite_t* sprite)
{
  const int count = wb_sprite_layer_count(sprite);
  bool is_first = true;
  long previous = LONG_MIN;
  while (true)
  {
    long order = LONG_MAX;
    for (int i = 0; i < count; i++)
    {
      const wb_layer_t* layer = wb_sprite_layer_at(sprite, i);
      long own = wb_layer_get_render_order(layer);
      if (is_drawn(layer) && own > previous && own < order) order = own;
    }
    if (order == LONG_MAX) return;
    if (is_first) printf("\ndrawn from back to front, by render_order\n");
    is_first = false;

    printf("  %ld:", order);
    const char* between = " ";
    for (int i = 0; i < count; i++)
    {
      const wb_layer_t* layer = wb_sprite_layer_at(sprite, i);
      if (!is_drawn(layer) || wb_layer_get_render_order(layer) != order) continue;
      printf("%s%s", between, wb_layer_get_name(layer));
      between = ", ";
    }
    printf("\n");
    previous = order;
  }
}

// The way that files count them, where one keyframe can hold several kinds of movement.
static int count_keyframes(const wb_sprite_t* sprite, const char* animation, int layer)
{
  int count = 0;
  for (int i = 0; i < wb_sprite_keyframe_count(sprite, animation, layer); i++)
  {
    const wb_keyframe_t keyframe = wb_sprite_get_keyframe(sprite, animation, layer, i);
    bool is_counted = false;
    for (int j = 0; j < i && !is_counted; j++)
    {
      const wb_keyframe_t other = wb_sprite_get_keyframe(sprite, animation, layer, j);
      is_counted = other.time == keyframe.time && other.ease_in == keyframe.ease_in &&
                   other.ease_out == keyframe.ease_out;
    }
    if (!is_counted) count++;
  }
  return count;
}

static bool is_drawn(const wb_layer_t* layer)
{
  return wb_layer_has_picture(layer) && !wb_layer_is_hidden(layer);
}

static const char* plural(int count)
{
  return count == 1 ? "" : "s";
}
