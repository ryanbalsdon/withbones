#include "unity.h"
#include "json_test_helpers.h"
#include "animation.h"

// What one animation gives at different times, and how it is saved.

static wb_animation_t *clip, *copy;
static const wb_keyframe_type_t translation = WB_KEYFRAME_TYPE_TRANSLATION;

void setUp(void)
{
  clip = wb_animation_alloc(0);
  copy = wb_animation_alloc(0);
  TEST_ASSERT_NOT_NULL(clip);
  TEST_ASSERT_NOT_NULL(copy);
}

void tearDown(void)
{
  copy = wb_animation_free(copy);
  clip = wb_animation_free(clip);
  TEST_ASSERT_NULL(clip);
}

static void test_name_and_length_can_be_changed(void)
{
  TEST_ASSERT_EQUAL_STRING("Unnamed Animation", wb_animation_get_name(clip));
  wb_animation_set_name(clip, "Name 1");
  TEST_ASSERT_EQUAL_STRING("Name 1", wb_animation_get_name(clip));
  wb_animation_set_name(clip, "The Second Name");
  TEST_ASSERT_EQUAL_STRING("The Second Name", wb_animation_get_name(clip));
  TEST_ASSERT_EQUAL_FLOAT(2, wb_animation_get_length(clip));
  wb_animation_set_length(clip, 23.54f);
  TEST_ASSERT_EQUAL_FLOAT(23.54f, wb_animation_get_length(clip));
}

// Give every channel a distinct range to catch swapped or mixed tracks.
static void add_tracks(void)
{
  for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++)
  {
    wb_animation_new_keyframe(clip, i, 0)->x = 10 * i;
    wb_animation_new_keyframe(clip, i, 2)->x = 10 * i + 1;
  }
}

static void assert_tracks(wb_animation_t* animation, float time, float fraction)
{
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(animation, time, values);
  for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++)
    TEST_ASSERT_EQUAL_FLOAT(10 * i + fraction, values[i].x);
}

static void assert_x(float expected, float time)
{
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(clip, time, values);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, expected, values[translation].x);
}

static void test_nonlooping_tracks_hold_their_endpoints(void)
{
  add_tracks();
  wb_animation_set_looping(clip, false);
  assert_tracks(clip, -1, 0);
  assert_tracks(clip, 0, 0);
  assert_tracks(clip, 1, 0.5f);
  assert_tracks(clip, 2, 1);
  assert_tracks(clip, 3, 1);
}

static void test_loop_wraps_at_duration_and_after_multiple_cycles(void)
{
  add_tracks();
  wb_animation_set_looping(clip, true);
  assert_tracks(clip, 2, 0);
  assert_tracks(clip, 3, 0.5f);
  assert_tracks(clip, 7, 0.5f);
}

// X travels from 0 to 1, so its value is the fraction of the move completed.
static float progress_at(float time)
{
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(clip, time, values);
  wb_vertex_t position = values[translation];
  TEST_ASSERT_EQUAL_FLOAT(-2 * position.x, position.y);
  TEST_ASSERT_EQUAL_FLOAT(4 * position.x, position.z);
  return position.x;
}

static void test_easing_changes_progress_on_all_axes(void)
{
  wb_keyframe_t* first = wb_animation_new_keyframe(clip, translation, 0);
  wb_keyframe_t* last = wb_animation_new_keyframe(clip, translation, 1);
  last->x = 1;
  last->y = -2;
  last->z = 4;

  TEST_ASSERT_EQUAL_FLOAT(0.25f, progress_at(0.25f));

  first->ease_out = true;
  TEST_ASSERT_LESS_THAN_FLOAT(0.25f, progress_at(0.25f));

  last->ease_in = true;
  TEST_ASSERT_LESS_THAN_FLOAT(0.25f, progress_at(0.25f));
  TEST_ASSERT_GREATER_THAN_FLOAT(0.75f, progress_at(0.75f));

  first->ease_out = false;
  TEST_ASSERT_GREATER_THAN_FLOAT(0.25f, progress_at(0.25f));
}

// Old files can have colour and alpha keyframes, which were kinds 4 and 5.
static void test_unknown_kinds_of_keyframe_are_ignored(void)
{
  wb_animation_new_keyframe(clip, WB_KEYFRAME_TYPE_COUNT, 0)->x = 5;
  wb_animation_new_keyframe(clip, -1, 0)->x = 5;
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(clip, 0, values);
  TEST_ASSERT_EQUAL_FLOAT(0, values[WB_KEYFRAME_TYPE_TRANSLATION].x);
  TEST_ASSERT_EQUAL_FLOAT(1, values[WB_KEYFRAME_TYPE_SCALE].x);
}

static void test_easing_survives_a_round_trip(void)
{
  wb_animation_new_keyframe(clip, translation, 0)->ease_out = true;
  wb_keyframe_t* last = wb_animation_new_keyframe(clip, translation, 1);
  last->x = 1;
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT], copied[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(clip, 0.25f, values);
  ROUND_TRIP(wb_animation, clip, copy);
  wb_animation_sample(copy, 0.25f, copied);
  TEST_ASSERT_LESS_THAN_FLOAT(0.25f, values[translation].x);
  TEST_ASSERT_EQUAL_FLOAT(values[translation].x, copied[translation].x);
}

static void test_round_trip_preserves_metadata_and_channel_values(void)
{
  add_tracks();
  wb_animation_set_name(clip, "walk");
  wb_animation_set_length(clip, 3);
  wb_animation_set_looping(clip, true);
  ROUND_TRIP(wb_animation, clip, copy);
  TEST_ASSERT_EQUAL_STRING("walk", wb_animation_get_name(copy));
  TEST_ASSERT_EQUAL_FLOAT(3, wb_animation_get_length(copy));
  assert_tracks(copy, 0, 0);
  assert_tracks(copy, 2, 1);
  assert_tracks(copy, 3, 0); // it still loops
}

static void test_name_can_be_replaced_with_part_of_itself(void)
{
  wb_animation_set_name(clip, "dino walk");
  wb_animation_set_name(clip, wb_animation_get_name(clip) + 5);
  TEST_ASSERT_EQUAL_STRING("walk", wb_animation_get_name(clip));
}

static void test_adding_keyframes_keeps_pointers_to_others(void)
{
  wb_animation_set_length(clip, 20);
  wb_keyframe_t* keys[20];
  for (int i = 0; i < 20; i++)
  {
    keys[i] = wb_animation_new_keyframe(clip, translation, i);
    TEST_ASSERT_NOT_NULL(keys[i]);
  }
  for (int i = 0; i < 20; i++)
    keys[i]->x = 3 * i;
  for (int i = 0; i < 20; i++)
  {
    wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
    wb_animation_sample(clip, i, values);
    TEST_ASSERT_EQUAL_FLOAT(3 * i, values[translation].x);
  }
}

static void test_missing_kinds_change_nothing_on_any_axis(void)
{
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(clip, 0, values);
  TEST_ASSERT_EACH_EQUAL_FLOAT(0, values[WB_KEYFRAME_TYPE_TRANSLATION].data, 3);
  TEST_ASSERT_EACH_EQUAL_FLOAT(0, values[WB_KEYFRAME_TYPE_ROTATION].data, 3);
  TEST_ASSERT_EACH_EQUAL_FLOAT(1, values[WB_KEYFRAME_TYPE_SCALE].data, 3);
}

static void test_moves_can_start_late(void)
{
  wb_animation_set_length(clip, 4);
  wb_animation_new_keyframe(clip, translation, 1)->x = 10;
  wb_animation_new_keyframe(clip, translation, 3)->x = 20;
  assert_x(10, 0.5f);
  assert_x(12.5f, 1.5f);
  assert_x(20, 3.5f);
}

static void test_easing_follows_a_circle(void)
{
  wb_keyframe_t* first = wb_animation_new_keyframe(clip, translation, 0);
  wb_keyframe_t* last = wb_animation_new_keyframe(clip, translation, 1);
  last->x = 1;
  first->ease_out = true;
  assert_x(1 - sqrtf(3) / 2, 1 / 3.0f);
  last->ease_in = true;
  assert_x(0.25f, 1 / 3.0f);
  first->ease_out = false;
  assert_x(0.5f, 1 / 3.0f);
}

static void test_loops_can_be_short_or_empty(void)
{
  wb_animation_new_keyframe(clip, translation, 0)->x = 0;
  wb_animation_new_keyframe(clip, translation, 0.5f)->x = 1;
  wb_animation_set_looping(clip, true);
  wb_animation_set_length(clip, 0.5f);
  assert_x(0.5f, 0.75f);
  wb_animation_set_length(clip, 0);
  assert_x(1, 2);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_name_and_length_can_be_changed);
  RUN_TEST(test_nonlooping_tracks_hold_their_endpoints);
  RUN_TEST(test_loop_wraps_at_duration_and_after_multiple_cycles);
  RUN_TEST(test_easing_changes_progress_on_all_axes);
  RUN_TEST(test_unknown_kinds_of_keyframe_are_ignored);
  RUN_TEST(test_easing_survives_a_round_trip);
  RUN_TEST(test_round_trip_preserves_metadata_and_channel_values);
  RUN_TEST(test_name_can_be_replaced_with_part_of_itself);
  RUN_TEST(test_adding_keyframes_keeps_pointers_to_others);
  RUN_TEST(test_missing_kinds_change_nothing_on_any_axis);
  RUN_TEST(test_moves_can_start_late);
  RUN_TEST(test_easing_follows_a_circle);
  RUN_TEST(test_loops_can_be_short_or_empty);
  return UNITY_END();
}
