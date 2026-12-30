#include "unity.h"
#include <withbones/edit.h>
#include <string.h>

// How solid layers are, and where they get it from. The body carries the arm, which carries the hand.

static wb_sprite_t* sprite;
static char saved[4096];

static wb_layer_t* add_layer(const char* name, const char* parent)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, name, parent);
  TEST_ASSERT_NOT_NULL(layer);
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(layer, i, i % 2, i / 2);
  return layer;
}

void setUp(void)
{
  sprite = wb_sprite_alloc();
  add_layer("body", NULL);
  add_layer("arm", "body");
  add_layer("hand", "arm");
}

void tearDown(void)
{
  sprite = wb_sprite_free(sprite);
}

static void set_alpha(const char* layer, float alpha)
{
  wb_layer_set_alpha(wb_sprite_get_layer(sprite, layer), alpha);
}

// Goes from one alpha to another in 1 second.
static void add_fade(const char* animation, const char* layer, float from, float to)
{
  const wb_keyframe_t first = {.type = WB_KEYFRAME_TYPE_ALPHA, .time = 0, .x = from};
  const wb_keyframe_t last = {.type = WB_KEYFRAME_TYPE_ALPHA, .time = 1, .x = to};
  TEST_ASSERT_TRUE(wb_sprite_add_animation(sprite, animation, layer));
  TEST_ASSERT_TRUE(wb_sprite_add_keyframe(sprite, animation, layer, first));
  TEST_ASSERT_TRUE(wb_sprite_add_keyframe(sprite, animation, layer, last));
}

static void assert_alphas(float body, float arm, float hand)
{
  const float expected[] = {body, arm, hand};
  const wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  int drawn = 0;
  for (int i = 0; i < 3; i++)
  {
    const wb_layer_t* layer = wb_sprite_layer_at(sprite, i);
    TEST_ASSERT_EQUAL_FLOAT(expected[i], wb_layer_get_movement(layer, WB_KEYFRAME_TYPE_ALPHA).x);
    if (expected[i] == 0) continue;
    const wb_colour_t colour = wb_mesh_get_colours(mesh)[drawn * 6];
    TEST_ASSERT_EQUAL_FLOAT(expected[i], colour.alpha);
    TEST_ASSERT_EQUAL_FLOAT(expected[i], colour.red); // a mesh has it multiplied already
    drawn++;
  }
  TEST_ASSERT_EQUAL_INT(drawn * 6, wb_mesh_vertex_count(mesh));
}

static void test_layers_start_solid(void)
{
  assert_alphas(1, 1, 1);
}

static void test_children_have_their_parents_alpha(void)
{
  set_alpha("body", 0.5f);
  assert_alphas(0.5f, 0.5f, 0.5f);
}

static void test_a_childs_own_alpha_replaces_its_parents(void)
{
  set_alpha("body", 0.5f);
  set_alpha("arm", 1);
  assert_alphas(0.5f, 1, 1);
  set_alpha("arm", WB_NO_ALPHA);
  assert_alphas(0.5f, 0.5f, 0.5f);
}

static void test_invisible_layers_are_not_drawn_but_their_children_can_be(void)
{
  set_alpha("body", 0);
  assert_alphas(0, 0, 0);
  set_alpha("hand", 0.25f);
  assert_alphas(0, 0, 0.25f);
}

static void test_a_keyframe_replaces_the_layers_alpha(void)
{
  set_alpha("arm", 0);
  add_fade("flash", "arm", 0.5f, 1);
  assert_alphas(1, 0, 0);
  wb_sprite_reset_animation_selection(sprite, "flash");
  assert_alphas(1, 0.5f, 0.5f);
  wb_sprite_set_time(sprite, 0.5f);
  assert_alphas(1, 0.75f, 0.75f);
  wb_sprite_reset_animation_selection(sprite, NULL);
  assert_alphas(1, 0, 0);
}

static void test_a_parents_keyframe_does_not_change_a_child_with_its_own_alpha(void)
{
  set_alpha("hand", 1);
  add_fade("vanish", "body", 1, 0);
  wb_sprite_reset_animation_selection(sprite, "vanish");
  wb_sprite_set_time(sprite, 1);
  assert_alphas(0, 0, 1);
}

static void test_the_last_animation_added_wins(void)
{
  add_fade("dim", "arm", 0.25f, 0.25f);
  add_fade("bright", "arm", 0.75f, 0.75f);
  wb_sprite_reset_animation_selection(sprite, "bright");
  wb_sprite_add_animation_selection(sprite, "dim", 0);
  assert_alphas(1, 0.75f, 0.75f);
}

static void test_an_animation_without_alpha_leaves_it_alone(void)
{
  set_alpha("arm", 0.5f);
  const wb_keyframe_t turn = {.type = WB_KEYFRAME_TYPE_ROTATION, .z = 90};
  wb_sprite_add_animation(sprite, "turn", "arm");
  wb_sprite_add_keyframe(sprite, "turn", "arm", turn);
  wb_sprite_reset_animation_selection(sprite, "turn");
  assert_alphas(1, 0.5f, 0.5f);
}

static void test_alpha_is_saved_only_where_it_is_set(void)
{
  set_alpha("arm", 0);
  set_alpha("hand", 1);
  add_fade("flash", "arm", 0, 0.5f);
  TEST_ASSERT_GREATER_THAN(0, wb_sprite_save(sprite, saved, sizeof(saved)));
  TEST_ASSERT_NOT_NULL(strstr(saved, "{\"time\":0,\"alpha\":0},{\"time\":1,\"alpha\":0.5}"));
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, saved));
  TEST_ASSERT_EQUAL_FLOAT(WB_NO_ALPHA, wb_layer_get_alpha(wb_sprite_get_layer(sprite, "body")));
  assert_alphas(1, 0, 1);
  wb_sprite_reset_animation_selection(sprite, "flash");
  wb_sprite_set_time(sprite, 1);
  assert_alphas(1, 0.5f, 1);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_layers_start_solid);
  RUN_TEST(test_children_have_their_parents_alpha);
  RUN_TEST(test_a_childs_own_alpha_replaces_its_parents);
  RUN_TEST(test_invisible_layers_are_not_drawn_but_their_children_can_be);
  RUN_TEST(test_a_keyframe_replaces_the_layers_alpha);
  RUN_TEST(test_a_parents_keyframe_does_not_change_a_child_with_its_own_alpha);
  RUN_TEST(test_the_last_animation_added_wins);
  RUN_TEST(test_an_animation_without_alpha_leaves_it_alone);
  RUN_TEST(test_alpha_is_saved_only_where_it_is_set);
  return UNITY_END();
}
