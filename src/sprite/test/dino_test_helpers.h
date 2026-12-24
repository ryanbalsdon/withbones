#ifndef DINO_TEST_HELPERS_H
#define DINO_TEST_HELPERS_H

#include "unity.h"
#include <withbones/sprite.h>
#include <stdio.h>

// Each dino test compares the dinosaur's mesh with a recording of it, to catch
// changes to its shape or to the order it is drawn in.

enum { TRIANGLES = 70 };

// The part of the body and the x and y of each corner.
typedef struct {
  const char* part;
  float corners[6];
} triangle_t;

static wb_sprite_t* dino;

void setUp(void)
{
  static char text[65536];
  FILE* file = fopen("viewer/shared/assets/dino.json", "rb");
  TEST_ASSERT_NOT_NULL(file);
  size_t length = fread(text, 1, sizeof(text) - 1, file);
  fclose(file);
  text[length] = 0;
  dino = wb_sprite_alloc();
  TEST_ASSERT_NOT_NULL(wb_sprite_load(dino, text));
}

void tearDown(void) { dino = wb_sprite_free(dino); }

// Pass NULL as the clip for the rest pose.
static wb_mesh_t* pose_dino(const char* clip, float time)
{
  wb_sprite_reset_animation_selection(dino, "Base Layout");
  if (clip) wb_sprite_add_animation_selection(dino, clip, 0);
  wb_sprite_set_time(dino, time);
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(dino);
  TEST_ASSERT_EQUAL_INT(3 * TRIANGLES, wb_mesh_vertex_count(mesh));
  // It has no colour tracks, so the image shows its own colours everywhere.
  TEST_ASSERT_EACH_EQUAL_FLOAT(1, wb_mesh_get_colour_buffer(mesh), 4 * 3 * TRIANGLES);
  return mesh;
}

// The values have this many numbers for each corner, starting with x and y.
static void assert_triangles(const triangle_t expected[TRIANGLES], const float* values, int stride)
{
  for (int i = 0; i < 3 * TRIANGLES; i++)
  {
    const triangle_t* triangle = &expected[i / 3];
    char message[80];
    snprintf(message, sizeof(message), "%s, row %d, corner %d", triangle->part, i / 3 + 1, i % 3 + 1);
    // The dinosaur is one unit tall and recorded to five decimal places.
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(1e-5f, triangle->corners[2 * (i % 3)], values[stride * i], message);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(1e-5f, triangle->corners[2 * (i % 3) + 1], values[stride * i + 1],
                                     message);
  }
}

#endif
