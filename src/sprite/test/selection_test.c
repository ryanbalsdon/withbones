#include "unity.h"
#include <withbones/sprite.h>
#include <stdio.h>

// Choosing which animations play, and combining them. They all move one layer, so its
// matrix shows the result.

static wb_sprite_t* sprite;

void setUp(void)
{
  sprite = wb_sprite_alloc();
  TEST_ASSERT_NOT_NULL(wb_sprite_add_layer(sprite, "body", NULL));
}

void tearDown(void)
{
  sprite = wb_sprite_free(sprite);
}

// Makes the animation if it is not there yet.
static void add_keyframe(const char* name, wb_keyframe_type_t type, float x, float y, float z)
{
  wb_sprite_add_animation(sprite, name, "body");
  TEST_ASSERT_TRUE(
      wb_sprite_add_keyframe(sprite, name, "body", (wb_keyframe_t){.type = type, .x = x, .y = y, .z = z}));
}

// Each animation takes two seconds to move by one, from its own starting place.
static void add_animation(const char* name, float start)
{
  wb_sprite_add_animation(sprite, name, "body");
  add_keyframe(name, WB_KEYFRAME_TYPE_TRANSLATION, start, 0, 0);
  wb_sprite_add_keyframe(sprite, name, "body",
                         (wb_keyframe_t){.type = WB_KEYFRAME_TYPE_TRANSLATION, .time = 2, .x = start + 1});
}

// Where the layer puts a point at this time.
static void assert_moves(float time, wb_point_t point, float x, float y)
{
  wb_sprite_set_time(sprite, time);
  wb_sprite_render_to_mesh(sprite);
  wb_vertex_t moved = wb_vertex_xy(point.x, point.y);
  wb_matrix_transform_vertex(wb_layer_get_matrix(wb_sprite_get_layer(sprite, "body")), &moved);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, x, moved.x);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, y, moved.y);
}

static void assert_position(float time, float expected)
{
  assert_moves(time, wb_point(0, 0), expected, 0);
}

static void test_selections_can_be_added_and_replaced(void)
{
  add_animation("walk", 1);
  add_animation("run", 2);
  assert_position(0, 0);
  wb_sprite_reset_animation_selection(sprite, "walk");
  assert_position(0, 1);
  wb_sprite_add_animation_selection(sprite, "missing", 0);
  wb_sprite_add_animation_selection(sprite, NULL, 0);
  wb_sprite_add_animation_selection(sprite, "run", 0);
  assert_position(0, 3);
  wb_sprite_reset_animation_selection(sprite, "run");
  assert_position(0, 2);
  wb_sprite_reset_animation_selection(sprite, "missing");
  assert_position(0, 0);
}

static void test_selecting_again_keeps_the_original_offset(void)
{
  add_animation("walk", 1);
  add_animation("run", 2);
  wb_sprite_add_animation_selection(sprite, "walk", 1);
  wb_sprite_add_animation_selection(sprite, "run", 0);
  wb_sprite_add_animation_selection(sprite, "walk", 1);
  wb_sprite_add_animation_selection(sprite, "walk", 0);
  assert_position(0, 3.5f);
}

static void test_offsets_affect_only_the_selected_animation(void)
{
  add_animation("walk", 1);
  add_animation("run", 2);
  wb_sprite_reset_animation_selection(sprite, "walk");
  wb_sprite_add_animation_selection(sprite, "run", 0);
  assert_position(0, 3);
  assert_position(1, 4);
  wb_sprite_reset_animation_selection(sprite, "walk");
  wb_sprite_add_animation_selection(sprite, "run", 1);
  assert_position(0, 3.5f);
  assert_position(1, 4.5f);
}

static void test_a_replaced_selection_forgets_its_offset(void)
{
  add_animation("walk", 1);
  wb_sprite_add_animation_selection(sprite, "walk", 1);
  assert_position(0, 1.5f);
  wb_sprite_reset_animation_selection(sprite, "walk");
  assert_position(0, 1);
}

static void test_many_animations_can_play_together(void)
{
  char name[WB_NAME_SIZE];
  for (int i = 1; i <= 10; i++)
  {
    snprintf(name, sizeof(name), "track%d", i);
    add_animation(name, i);
    wb_sprite_add_animation_selection(sprite, name, 0);
  }
  assert_position(0, 55);
}

static void test_animations_keep_their_names_after_a_reload(void)
{
  add_animation("walk", 1);
  add_animation("run", 2);
  char text[4096];
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, sizeof(text)) > 0);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  assert_position(0, 0);
  wb_sprite_reset_animation_selection(sprite, "walk");
  assert_position(0, 1);
  assert_position(2, 2);
  wb_sprite_reset_animation_selection(sprite, "run");
  assert_position(0, 2);
  assert_position(2, 3);
}

static void test_only_the_layers_that_have_an_animation_move(void)
{
  wb_sprite_add_layer(sprite, "other", NULL);
  wb_sprite_add_animation(sprite, "walk", "other");
  wb_sprite_add_keyframe(sprite, "walk", "other",
                         (wb_keyframe_t){.type = WB_KEYFRAME_TYPE_TRANSLATION, .x = 9});
  add_animation("run", 2);
  wb_sprite_reset_animation_selection(sprite, "walk");
  assert_position(0, 0);
  TEST_ASSERT_EQUAL_FLOAT(9, wb_layer_get_matrix(wb_sprite_get_layer(sprite, "other"))->m41);
}

// The empty one is between them, so its place in the list has to move as well.
static void test_keyframes_can_be_added_in_any_order(void)
{
  wb_sprite_add_animation(sprite, "walk", "body");
  wb_sprite_add_animation(sprite, "empty", "body");
  wb_sprite_add_animation(sprite, "run", "body");
  for (int i = 0; i < 10; i++)
  {
    const wb_keyframe_t step = {.type = WB_KEYFRAME_TYPE_TRANSLATION, .time = 0.2f * i, .x = i};
    wb_keyframe_t stride = step;
    stride.x = 100 * i;
    TEST_ASSERT_TRUE(wb_sprite_add_keyframe(sprite, "run", "body", stride));
    TEST_ASSERT_TRUE(wb_sprite_add_keyframe(sprite, "walk", "body", step));
  }
  add_keyframe("empty", WB_KEYFRAME_TYPE_TRANSLATION, 7, 0, 0);
  for (int i = 0; i < 10; i++)
  {
    wb_sprite_reset_animation_selection(sprite, "walk");
    assert_position(0.2f * i, i);
    wb_sprite_reset_animation_selection(sprite, "empty");
    assert_position(0.2f * i, 7);
    wb_sprite_reset_animation_selection(sprite, "run");
    assert_position(0.2f * i, 100 * i);
  }
}

static void test_keyframes_need_an_animation_that_exists(void)
{
  add_animation("walk", 1);
  TEST_ASSERT_FALSE(wb_sprite_add_keyframe(sprite, "missing", "body", (wb_keyframe_t){0}));
  TEST_ASSERT_FALSE(wb_sprite_add_keyframe(sprite, "walk", "missing", (wb_keyframe_t){0}));
  TEST_ASSERT_FALSE(wb_sprite_add_keyframe(sprite, NULL, NULL, (wb_keyframe_t){0}));
}

static void select_both(void)
{
  wb_sprite_reset_animation_selection(sprite, "first");
  wb_sprite_add_animation_selection(sprite, "second", 0);
}

static void test_scales_multiply(void)
{
  add_keyframe("first", WB_KEYFRAME_TYPE_SCALE, 0.5f, 3, 1);
  add_keyframe("second", WB_KEYFRAME_TYPE_SCALE, 0.25f, 4, 1);
  select_both();
  assert_moves(0, wb_point(1, 1), 0.125f, 12);
}

static void test_translations_add_up(void)
{
  add_keyframe("first", WB_KEYFRAME_TYPE_TRANSLATION, 1, 2, 0);
  add_keyframe("second", WB_KEYFRAME_TYPE_TRANSLATION, 10, 20, 0);
  select_both();
  assert_moves(0, wb_point(0, 0), 11, 22);
}

static void test_rotations_add_up(void)
{
  add_keyframe("first", WB_KEYFRAME_TYPE_ROTATION, 0, 0, 30);
  add_keyframe("second", WB_KEYFRAME_TYPE_ROTATION, 0, 0, 60);
  select_both();
  assert_moves(0, wb_point(1, 0), 0, 1);
}

// Half a turn around a point puts the origin twice as far away as the point.
static void test_rotation_centres_add_up(void)
{
  add_keyframe("first", WB_KEYFRAME_TYPE_ROTATION_CENTRE, 1, 2, 0);
  add_keyframe("second", WB_KEYFRAME_TYPE_ROTATION_CENTRE, 3, 5, 0);
  add_keyframe("turn", WB_KEYFRAME_TYPE_ROTATION, 0, 0, 180);
  select_both();
  wb_sprite_add_animation_selection(sprite, "turn", 0);
  assert_moves(0, wb_point(0, 0), 8, 14);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_selections_can_be_added_and_replaced);
  RUN_TEST(test_selecting_again_keeps_the_original_offset);
  RUN_TEST(test_offsets_affect_only_the_selected_animation);
  RUN_TEST(test_a_replaced_selection_forgets_its_offset);
  RUN_TEST(test_many_animations_can_play_together);
  RUN_TEST(test_animations_keep_their_names_after_a_reload);
  RUN_TEST(test_only_the_layers_that_have_an_animation_move);
  RUN_TEST(test_keyframes_can_be_added_in_any_order);
  RUN_TEST(test_keyframes_need_an_animation_that_exists);
  RUN_TEST(test_scales_multiply);
  RUN_TEST(test_translations_add_up);
  RUN_TEST(test_rotations_add_up);
  RUN_TEST(test_rotation_centres_add_up);
  return UNITY_END();
}
