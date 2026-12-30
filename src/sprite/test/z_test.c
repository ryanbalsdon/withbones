#include "unity.h"
#include <withbones/edit.h>
#include <stdlib.h>
#include <string.h>

// Which layers are in front, and where they get that from. The body carries the arm, which carries the
// hand. The hat is on its own.

static wb_sprite_t* sprite;
static char saved[4096];

static void add_layer(const char* name, const char* parent)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, name, parent);
  TEST_ASSERT_NOT_NULL(layer);
  // Each one is as wide as its place in the list, so that a mesh shows which is which.
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(layer, i, i % 2 * wb_sprite_layer_count(sprite), i / 2);
}

void setUp(void)
{
  sprite = wb_sprite_alloc();
  add_layer("body", NULL);
  add_layer("arm", "body");
  add_layer("hand", "arm");
  add_layer("hat", NULL);
}

void tearDown(void)
{
  sprite = wb_sprite_free(sprite);
}

static void set_z(const char* layer, int z)
{
  wb_layer_set_z(wb_sprite_get_layer(sprite, layer), z);
}

static void add_z(const char* animation, const char* layer, float time, float z, wb_easing_t easing)
{
  const wb_keyframe_t keyframe = {.type = WB_KEYFRAME_TYPE_Z, .time = time, .z = z, .easing = easing};
  if (!wb_sprite_has_animation(sprite, animation, wb_sprite_find_layer(sprite, layer)))
    wb_sprite_add_animation(sprite, animation, layer);
  TEST_ASSERT_TRUE(wb_sprite_add_keyframe(sprite, animation, layer, keyframe));
}

// The names go from back to front.
static void assert_drawn(const char* a, const char* b, const char* c, const char* d)
{
  const char* expected[] = {a, b, c, d};
  const wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  for (int i = 0; i < 4; i++)
  {
    int layer = (int)wb_mesh_get_positions(mesh)[i * 6 + 1].x - 1; // the lower right corner
    TEST_ASSERT_EQUAL_STRING(expected[i], wb_layer_get_name(wb_sprite_layer_at(sprite, layer)));
  }
}

static void assert_z(const char* layer, float z)
{
  wb_sprite_render_to_mesh(sprite);
  TEST_ASSERT_EQUAL_FLOAT(z, wb_layer_get_movement(wb_sprite_get_layer(sprite, layer), WB_KEYFRAME_TYPE_Z).z);
}

static void test_children_come_with_their_parent(void)
{
  assert_drawn("body", "arm", "hand", "hat");
  set_z("body", 1);
  assert_drawn("hat", "body", "arm", "hand");
  set_z("arm", -1);
  assert_drawn("arm", "hand", "hat", "body");
  set_z("hand", 5);
  assert_z("hand", 5);
  assert_drawn("arm", "hat", "body", "hand");
}

static void test_a_keyframe_adds_to_the_layout(void)
{
  set_z("arm", 1);
  set_z("hand", 1);
  add_z("reach", "arm", 0, -2, WB_EASING_LINEAR);
  assert_z("hand", 2);
  wb_sprite_reset_animation_selection(sprite, "reach");
  assert_z("arm", -1);
  assert_z("hand", 0);
  assert_drawn("arm", "body", "hand", "hat");
}

static void test_animations_that_play_together_add_up(void)
{
  add_z("one", "arm", 0, 1, WB_EASING_LINEAR);
  add_z("two", "arm", 0, 2, WB_EASING_LINEAR);
  wb_sprite_reset_animation_selection(sprite, "one");
  wb_sprite_add_animation_selection(sprite, "two", 0);
  assert_z("hand", 3);
}

static void test_easing_changes_when_layers_cross(void)
{
  // The hat goes from the front of the body to the back. It is only behind once it is below 0.
  const struct {
    wb_easing_t easing;
    float before, after;
  } crossings[] = {
      {WB_EASING_IN_OUT_SINE, 0.49f, 0.51f},
      {WB_EASING_LINEAR, 0.49f, 0.51f},
      {WB_EASING_IN_SINE, 0.66f, 0.68f},
      {WB_EASING_OUT_SINE, 0.32f, 0.34f},
      {WB_EASING_HOLD, 0.99f, 1},
  };
  for (int i = 0; i < 5; i++)
  {
    tearDown();
    setUp();
    add_z("pass", "hat", 0, 1, crossings[i].easing);
    add_z("pass", "hat", 1, -1, WB_EASING_LINEAR);
    wb_sprite_reset_animation_selection(sprite, "pass");
    wb_sprite_set_time(sprite, crossings[i].before);
    assert_drawn("body", "arm", "hand", "hat");
    wb_sprite_set_time(sprite, crossings[i].after);
    assert_drawn("hat", "body", "arm", "hand");
  }
}

static void test_a_group_keeps_its_own_order_while_it_moves(void)
{
  set_z("arm", 2);
  set_z("hand", 1);
  add_z("pass", "arm", 0, 0, WB_EASING_IN_OUT_SINE);
  add_z("pass", "arm", 1, -9, WB_EASING_LINEAR);
  wb_sprite_reset_animation_selection(sprite, "pass");
  for (int i = 0; i <= 100; i++)
  {
    wb_sprite_set_time(sprite, i / 100.0f);
    wb_sprite_render_to_mesh(sprite);
    float arm = wb_layer_get_movement(wb_sprite_get_layer(sprite, "arm"), WB_KEYFRAME_TYPE_Z).z;
    assert_z("hand", arm + 1);
  }
}

// The arm gets there with its parent, and the hat on its own.
static void test_layers_that_should_be_level_never_swap(void)
{
  srand(7);
  for (int i = 0; i < 200; i++)
  {
    tearDown();
    setUp();
    int body = rand() % 2001 - 1000, arm = rand() % 2001 - 1000;
    int from = rand() % 10001 - 5000, to = rand() % 10001 - 5000;
    set_z("body", body);
    set_z("arm", arm);
    set_z("hat", body + arm);
    const char* moving[] = {"body", "hat"};
    for (int j = 0; j < 2; j++)
    {
      add_z("pass", moving[j], 0, from, WB_EASING_IN_OUT_SINE);
      add_z("pass", moving[j], 1, to, WB_EASING_LINEAR);
    }
    wb_sprite_reset_animation_selection(sprite, "pass");
    for (int j = 0; j <= 100; j++)
    {
      wb_sprite_set_time(sprite, j / 100.0f);
      wb_sprite_render_to_mesh(sprite);
      float arm_z = wb_layer_get_movement(wb_sprite_get_layer(sprite, "arm"), WB_KEYFRAME_TYPE_Z).z;
      float hat_z = wb_layer_get_movement(wb_sprite_get_layer(sprite, "hat"), WB_KEYFRAME_TYPE_Z).z;
      TEST_ASSERT_TRUE_MESSAGE(arm_z == hat_z, "the arm and the hat are not level");
    }
  }
}

static void test_z_is_saved_as_whole_numbers_and_only_where_it_is_set(void)
{
  set_z("arm", -2);
  add_z("pass", "arm", 0, 0, WB_EASING_IN_OUT_SINE);
  add_z("pass", "arm", 1, 2.75f, WB_EASING_HOLD);
  TEST_ASSERT_GREATER_THAN(0, wb_sprite_save(sprite, saved, sizeof(saved)));
  TEST_ASSERT_NOT_NULL(strstr(saved, "{\"name\":\"arm\",\"z\":-2,"));
  TEST_ASSERT_NOT_NULL(strstr(saved, "{\"name\":\"body\",\"cut\""));
  TEST_ASSERT_NOT_NULL(strstr(saved, "[{\"time\":0,\"z\":0},{\"time\":1,\"z\":3,\"easing\":\"hold\"}]"));
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, saved));
  TEST_ASSERT_EQUAL_INT(-2, wb_layer_get_z(wb_sprite_get_layer(sprite, "arm")));
  wb_sprite_reset_animation_selection(sprite, "pass");
  wb_sprite_set_time(sprite, 1);
  assert_z("hand", 1);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_children_come_with_their_parent);
  RUN_TEST(test_a_keyframe_adds_to_the_layout);
  RUN_TEST(test_animations_that_play_together_add_up);
  RUN_TEST(test_easing_changes_when_layers_cross);
  RUN_TEST(test_a_group_keeps_its_own_order_while_it_moves);
  RUN_TEST(test_layers_that_should_be_level_never_swap);
  RUN_TEST(test_z_is_saved_as_whole_numbers_and_only_where_it_is_set);
  return UNITY_END();
}
