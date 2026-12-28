#include "unity.h"
#include <stdbool.h>
#include <stdlib.h>

// What happens when memory runs out. The source files are included here, instead of
// linked, so that these functions can stand in for the ones they allocate with.

static int until_failure; // how many more allocations will work
static int in_use;        // how many have not been freed

static bool has_run_out(void)
{
  return until_failure-- <= 0;
}

static void* test_calloc(size_t count, size_t size)
{
  if (has_run_out()) return NULL;
  in_use++;
  return calloc(count, size);
}

static void* test_malloc(size_t size)
{
  if (has_run_out()) return NULL;
  in_use++;
  return malloc(size);
}

static void* test_realloc(void* memory, size_t size)
{
  if (has_run_out()) return NULL;
  if (memory == NULL) in_use++;
  return realloc(memory, size);
}

static void test_free(void* memory)
{
  if (memory != NULL) in_use--;
  free(memory);
}

#define calloc test_calloc
#define malloc test_malloc
#define realloc test_realloc
#define free test_free
#include "../mesh.c"
#include "../animation.c"
#include "../animation_controller.c"
#define min layer_min
#include "../layer.c"
#undef min
#include "../sprite.c"
#include "../../particles/blaster.c"

void setUp(void)
{
  in_use = 0;
}

void tearDown(void)
{
}

// Lets one more allocation work each time until the whole thing succeeds.
#define FAIL_AT_EVERY_POINT(type, alloc, release, allocations)                                               \
  for (int i = 0; i <= allocations; i++)                                                                     \
  {                                                                                                          \
    until_failure = i;                                                                                       \
    type* made = alloc;                                                                                      \
    if (i < allocations) TEST_ASSERT_NULL(made);                                                             \
    if (i == allocations) TEST_ASSERT_NOT_NULL(made);                                                        \
    TEST_ASSERT_NULL(release(made));                                                                         \
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, in_use, "memory was not freed");                                        \
  }

static void test_a_failed_alloc_returns_null_and_leaves_nothing_behind(void)
{
  FAIL_AT_EVERY_POINT(wb_mesh_t, wb_mesh_alloc(), wb_mesh_free, 1);
  FAIL_AT_EVERY_POINT(wb_animation_t, wb_animation_alloc(), wb_animation_free, 1);
  FAIL_AT_EVERY_POINT(wb_animation_controller_t, wb_animation_controller_alloc(),
                      wb_animation_controller_free, 1);
  FAIL_AT_EVERY_POINT(wb_layer_t, wb_layer_alloc(), wb_layer_free, 2);
  FAIL_AT_EVERY_POINT(wb_sprite_t, wb_sprite_alloc(), wb_sprite_free, 2);
  FAIL_AT_EVERY_POINT(wb_blaster_t, wb_blaster_alloc(10), wb_blaster_free, 2);
}

// Returns whether every step worked.
static bool build_and_draw(wb_sprite_t* sprite)
{
  wb_layer_t* body = wb_sprite_add_layer(sprite, "body", NULL);
  wb_layer_t* head = wb_sprite_add_layer(sprite, "head", "body");
  wb_animation_t* walk = wb_sprite_add_animation(sprite, "walk", "body");
  wb_keyframe_t* key = NULL;
  if (walk != NULL) key = wb_animation_new_keyframe(walk, WB_KEYFRAME_TYPE_TRANSLATION, 0);
  wb_sprite_add_animation_selection(sprite, "walk", 0);
  int count = wb_mesh_vertex_count(wb_sprite_render_to_mesh(sprite));
  return body != NULL && head != NULL && key != NULL && count == 12;
}

static void test_a_sprite_can_run_out_of_memory_at_any_point(void)
{
  bool worked = false;
  int failures = 0;
  while (!worked && failures < 100)
  {
    until_failure = 2;
    wb_sprite_t* sprite = wb_sprite_alloc();
    until_failure = failures;
    worked = build_and_draw(sprite);
    if (!worked) failures++;
    wb_sprite_free(sprite);
    TEST_ASSERT_EQUAL_INT(0, in_use);
  }
  TEST_ASSERT_TRUE(worked && failures > 10);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_a_failed_alloc_returns_null_and_leaves_nothing_behind);
  RUN_TEST(test_a_sprite_can_run_out_of_memory_at_any_point);
  return UNITY_END();
}
