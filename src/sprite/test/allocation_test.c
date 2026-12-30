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
#include "../layer.c"
#include "../sprite.c"
#include "../json.c"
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
  FAIL_AT_EVERY_POINT(wb_sprite_t, wb_sprite_alloc(), wb_sprite_free, 2);
  FAIL_AT_EVERY_POINT(wb_blaster_t, wb_blaster_alloc(10), wb_blaster_free, 2);
}

// Returns whether every step worked.
static bool build_and_draw(wb_sprite_t* sprite)
{
  wb_layer_t* body = wb_sprite_add_layer(sprite, "body", NULL);
  if (body != NULL) wb_layer_set_vertex(body, 0, 1, 1);
  wb_layer_t* head = wb_sprite_add_layer(sprite, "head", "body");
  if (head != NULL) wb_layer_set_vertex(head, 0, 1, 1);
  bool walks = wb_sprite_add_animation(sprite, "walk", "body");
  bool moves = wb_sprite_add_keyframe(sprite, "walk", "body", (wb_keyframe_t){0});
  wb_sprite_add_animation_selection(sprite, "walk", 0);
  int count = wb_mesh_vertex_count(wb_sprite_render_to_mesh(sprite));
  return body != NULL && head != NULL && walks && moves && count == 12;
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
  TEST_ASSERT_TRUE(worked && failures >= 6);
}

// Each list holds more than four things, so any that had to grow would take extra allocations.
static void test_loading_allocates_each_list_once(void)
{
  static const char text[] =
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"a\", \"children\": [{\"name\": \"b\"}, "
      "{\"name\": \"c\", \"children\": [{\"name\": \"d\"}]}]}, {\"name\": \"e\"}], \"animations\": ["
      "{\"name\": \"1\", \"length\": 1, \"layers\": {"
      "\"b\": [{\"time\": 0, \"rotation\": 1, \"scale\": [1, 1]}, {\"time\": 1, \"pivot\": [1, 1]}], "
      "\"d\": [{\"time\": 0, \"rotation\": 1, \"translation\": [1, 1], \"easing\": \"linear\"}], \"a\": "
      "[]}}, "
      "{\"name\": \"2\", \"length\": 1, \"layers\": {\"a\": [], \"b\": []}}]}";
  const int needed = 5; // the parsed text and four lists
  for (int i = 0; i <= needed; i++)
  {
    until_failure = 100;
    wb_sprite_t* sprite = wb_sprite_alloc();
    wb_sprite_add_layer(sprite, "kept", NULL);
    until_failure = i;
    bool loaded = wb_sprite_load(sprite, text) != NULL;
    TEST_ASSERT_EQUAL(i == needed, loaded);
    TEST_ASSERT_EQUAL(!loaded, wb_sprite_get_layer(sprite, "kept") != NULL);
    TEST_ASSERT_EQUAL(loaded, wb_sprite_get_layer(sprite, "e") != NULL);
    wb_sprite_free(sprite);
    TEST_ASSERT_EQUAL_INT(0, in_use);
  }
}

static void test_only_the_first_draw_allocates(void)
{
  until_failure = 100;
  wb_sprite_t* sprite = wb_sprite_alloc();
  const char* names[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i"};
  for (int i = 0; i < 9; i++)
    wb_layer_set_vertex(wb_sprite_add_layer(sprite, names[i], NULL), 0, 1, 1);
  until_failure = 4; // the turns, positions, uvs and colours
  TEST_ASSERT_EQUAL_INT(9 * 6, wb_mesh_vertex_count(wb_sprite_render_to_mesh(sprite)));
  // Stretching the layers doubles their triangles, and there is already room for those.
  for (int i = 0; i < 9; i++)
    wb_sprite_follow(sprite, names[i], 0, "a", false);
  TEST_ASSERT_EQUAL_INT(9 * 12, wb_mesh_vertex_count(wb_sprite_render_to_mesh(sprite)));
  TEST_ASSERT_EQUAL_INT(0, until_failure);
  wb_sprite_free(sprite);
  TEST_ASSERT_EQUAL_INT(0, in_use);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_a_failed_alloc_returns_null_and_leaves_nothing_behind);
  RUN_TEST(test_a_sprite_can_run_out_of_memory_at_any_point);
  RUN_TEST(test_loading_allocates_each_list_once);
  RUN_TEST(test_only_the_first_draw_allocates);
  return UNITY_END();
}
