// See info.h.

#include "info.h"
#include <withbones/edit.h>
#include <math.h>
#include <stdio.h>

static void print_animation(wb_sprite_t* sprite, const char* name);
static void print_layers(const wb_sprite_t* sprite, int parent, int depth);
static void print_drawing_order(wb_sprite_t* sprite, const char* animation, float time);
static float find_z(const wb_sprite_t* sprite, int layer);
static int count_keyframes(const wb_sprite_t* sprite, const char* animation, int layer);
static bool is_drawn(const wb_layer_t* layer);
static const char* plural(int count);

void info_print(wb_sprite_t* sprite, const char* path, const char* animation, float time)
{
  int layers = wb_sprite_layer_count(sprite), animations = wb_sprite_animation_count(sprite);
  printf("%s is a valid sprite\n", path);
  const char* file = wb_sprite_get_image_file(sprite);
  const wb_size_t size = wb_sprite_get_image_size(sprite);
  printf("image %s, %g by %g pixels\n", file != NULL ? file : "with no file", size.width, size.height);
  const wb_size_t frame = wb_sprite_get_frame_size(sprite);
  if (frame.width > 0) printf("frame %g by %g pixels\n", frame.width, frame.height);
  if (frame.width == 0) printf("no frame\n");
  printf("scale %g, %d layer%s, %d animation%s\n", wb_sprite_get_scale(sprite), layers, plural(layers),
         animations, plural(animations));

  printf("\nanimations%s\n", animations == 0 ? ": none" : "");
  for (int i = 0; i < animations; i++)
    print_animation(sprite, wb_sprite_animation_name(sprite, i));

  printf("\nlayers%s\n", layers == 0 ? ": none" : "");
  print_layers(sprite, WB_NO_LAYER, 1);
  print_drawing_order(sprite, animation, time);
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
    if (wb_layer_get_z(layer) != 0) printf(" (z %d)", wb_layer_get_z(layer));
    if (wb_layer_get_alpha(layer) >= 0) printf(" (alpha %g)", wb_layer_get_alpha(layer));
    printf("\n");
    print_layers(sprite, i, depth + 1);
  }
}

// One line for each z that a layer has, with the layers that share it.
static void print_drawing_order(wb_sprite_t* sprite, const char* animation, float time)
{
  wb_sprite_reset_animation_selection(sprite, animation);
  wb_sprite_set_time(sprite, time);
  wb_sprite_render_to_mesh(sprite); // works out every z and alpha
  const int count = wb_sprite_layer_count(sprite);
  bool is_first = true;
  float previous = -INFINITY;
  while (true)
  {
    float z = INFINITY;
    for (int i = 0; i < count; i++)
    {
      float own = find_z(sprite, i);
      if (is_drawn(wb_sprite_layer_at(sprite, i)) && own > previous && own < z) z = own;
    }
    if (z == INFINITY) return;
    if (is_first && animation == NULL) printf("\nlayout");
    if (is_first && animation != NULL) printf("\n%s at %g s", animation, time);
    if (is_first) printf(" drawn from back to front, by z with the parents' z added\n");
    is_first = false;

    printf("  %g:", z);
    const char* between = " ";
    for (int i = 0; i < count; i++)
    {
      const wb_layer_t* layer = wb_sprite_layer_at(sprite, i);
      if (!is_drawn(layer) || find_z(sprite, i) != z) continue;
      printf("%s%s", between, wb_layer_get_name(layer));
      const float alpha = wb_layer_get_movement(layer, WB_KEYFRAME_TYPE_ALPHA).x;
      if (alpha < 1) printf(" (alpha %.3g)", alpha);
      between = ", ";
    }
    printf("\n");
    previous = z;
  }
}

// With everything that its parents and the animation add, as it was last drawn.
static float find_z(const wb_sprite_t* sprite, int layer)
{
  return wb_layer_get_movement(wb_sprite_layer_at(sprite, layer), WB_KEYFRAME_TYPE_Z).z;
}

// The way that files count them, where one keyframe can hold several kinds of movement.
static int count_keyframes(const wb_sprite_t* sprite, const char* animation, int layer)
{
  int movements, count = 0;
  const wb_keyframe_t* keyframes = wb_sprite_list_keyframes(sprite, animation, layer, &movements);
  for (int i = 0; i < movements; i++)
  {
    bool is_counted = false;
    for (int j = 0; j < i && !is_counted; j++)
      is_counted = keyframes[j].time == keyframes[i].time && keyframes[j].easing == keyframes[i].easing;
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
