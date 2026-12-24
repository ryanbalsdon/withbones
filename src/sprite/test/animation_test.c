#include "unity.h"
#include "json_test_helpers.h"
#include <withbones/animation.h>

static wb_animation_t *clip, *copy;
static const wb_keyframe_type_t translation = WB_KEYFRAME_TYPE_TRANSLATION;

void setUp(void)
{
  clip = wb_animation_alloc();
  copy = wb_animation_alloc();
  TEST_ASSERT_NOT_NULL(clip);
  TEST_ASSERT_NOT_NULL(copy);
}

void tearDown(void)
{
  copy = wb_animation_free(copy);
  clip = wb_animation_free(clip);
  TEST_ASSERT_NULL(clip);
}

static void test_closest_keyframe_on_each_side_of_midpoint(void)
{
  TEST_ASSERT_EQUAL_INT(0, wb_animation_keyframe_count(clip));
  TEST_ASSERT_NULL(wb_animation_closest_keyframe(clip, translation, 0));
  wb_keyframe_t* first = wb_animation_new_keyframe(clip, translation, 0);
  TEST_ASSERT_EQUAL_INT(1, wb_animation_keyframe_count(clip));
  wb_keyframe_t* last = wb_animation_new_keyframe(clip, translation, 2);
  TEST_ASSERT_EQUAL_INT(2, wb_animation_keyframe_count(clip));
  TEST_ASSERT_EQUAL_FLOAT(0, first->time);
  TEST_ASSERT_EQUAL_FLOAT(2, last->time);
  TEST_ASSERT_EQUAL_PTR(first, wb_animation_closest_keyframe(clip, translation, 0.5f));
  TEST_ASSERT_EQUAL_PTR(last, wb_animation_closest_keyframe(clip, translation, 1.5f));
}

static void test_reset_discards_name_length_and_tracks(void)
{
  TEST_ASSERT_EQUAL_STRING("Unnamed Animation", wb_animation_get_name(clip));
  wb_animation_set_name(clip, "Name 1");
  TEST_ASSERT_EQUAL_STRING("Name 1", wb_animation_get_name(clip));
  wb_animation_set_name(clip, "The Second Name");
  TEST_ASSERT_EQUAL_STRING("The Second Name", wb_animation_get_name(clip));
  wb_animation_new_keyframe(clip, translation, 0);
  wb_animation_set_length(clip, 23.54f);
  TEST_ASSERT_EQUAL_FLOAT(23.54f, wb_animation_get_length(clip));
  wb_animation_reset(clip);
  TEST_ASSERT_EQUAL_FLOAT(2, wb_animation_get_length(clip));
  TEST_ASSERT_EQUAL_INT(0, wb_animation_keyframe_count(clip));
  TEST_ASSERT_EQUAL_STRING("Unnamed Animation", wb_animation_get_name(clip));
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
  wb_frame_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_update_current_frame(animation, values, time);
  for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++) TEST_ASSERT_EQUAL_FLOAT(10 * i + fraction, values[i].x);
}

static void test_nonlooping_tracks_hold_their_endpoints(void)
{
  add_tracks();
  wb_animation_set_looping(clip, false);
  TEST_ASSERT_FALSE(wb_animation_get_looping(clip));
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
  TEST_ASSERT_TRUE(wb_animation_get_looping(clip));
  assert_tracks(clip, 2, 0);
  assert_tracks(clip, 3, 0.5f);
  assert_tracks(clip, 7, 0.5f);
}

// X travels from 0 to 1, so its value is the fraction of the move completed.
static float progress_at(float time)
{
  wb_frame_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_update_current_frame(clip, values, time);
  wb_frame_t position = values[translation];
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

static void test_unknown_kinds_of_keyframe_are_ignored(void)
{
  wb_animation_new_keyframe(clip, WB_KEYFRAME_TYPE_COUNT, 0)->x = 5;
  wb_animation_new_keyframe(clip, -1, 0)->x = 5;
  wb_frame_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_update_current_frame(clip, values, 0);
  TEST_ASSERT_EQUAL_FLOAT(0, values[WB_KEYFRAME_TYPE_TRANSLATION].x);
  TEST_ASSERT_EQUAL_FLOAT(1, values[WB_KEYFRAME_TYPE_ALPHA].x);
}

static void test_deleting_an_empty_track_leaves_other_tracks_alone(void)
{
  add_tracks();
  TEST_ASSERT_EQUAL_INT(12, wb_animation_keyframe_count(clip));
  wb_animation_delete_keyframe(clip, translation, 2);
  TEST_ASSERT_EQUAL_INT(11, wb_animation_keyframe_count(clip));
  wb_keyframe_t* remaining = wb_animation_closest_keyframe(clip, translation, 1.5f);
  TEST_ASSERT_NOT_NULL(remaining);
  TEST_ASSERT_EQUAL_FLOAT(0, remaining->time);
  wb_animation_delete_keyframe(clip, translation, 0);
  TEST_ASSERT_EQUAL_INT(10, wb_animation_keyframe_count(clip));
  wb_animation_delete_keyframe(clip, translation, 0);
  TEST_ASSERT_EQUAL_INT(10, wb_animation_keyframe_count(clip));
}

static void test_round_trip_preserves_metadata_and_channel_values(void)
{
  add_tracks();
  wb_animation_set_name(clip, "walk");
  wb_animation_set_length(clip, 3);
  wb_animation_set_looping(clip, true);
  ROUND_TRIP(wb_animation, clip, copy);
  TEST_ASSERT_EQUAL_STRING("walk", wb_animation_get_name(copy));
  TEST_ASSERT_TRUE(wb_animation_get_looping(copy));
  TEST_ASSERT_EQUAL_FLOAT(3, wb_animation_get_length(copy));
  TEST_ASSERT_EQUAL_INT(12, wb_animation_keyframe_count(copy));
  assert_tracks(copy, 0, 0);
  assert_tracks(copy, 2, 1);
}

static void test_name_can_be_replaced_with_part_of_itself(void)
{
  wb_animation_set_name(clip, "dino walk");
  wb_animation_set_name(clip, wb_animation_get_name(clip) + 5);
  TEST_ASSERT_EQUAL_STRING("walk", wb_animation_get_name(clip));
}

static void test_keyframe_growth_and_deletion_preserve_other_pointers(void)
{
  wb_animation_set_length(clip, 20);
  wb_keyframe_t* keys[20];
  for (int i = 0; i < 20; i++)
  {
    keys[i] = wb_animation_new_keyframe(clip, translation, i);
    TEST_ASSERT_NOT_NULL(keys[i]);
  }
  wb_animation_delete_keyframe(clip, translation, 7);
  TEST_ASSERT_EQUAL_INT(19, wb_animation_keyframe_count(clip));
  for (int i = 0; i < 20; i++)
    if (i != 7) TEST_ASSERT_EQUAL_PTR(keys[i], wb_animation_closest_keyframe(clip, translation, i));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_closest_keyframe_on_each_side_of_midpoint);
  RUN_TEST(test_reset_discards_name_length_and_tracks);
  RUN_TEST(test_nonlooping_tracks_hold_their_endpoints);
  RUN_TEST(test_loop_wraps_at_duration_and_after_multiple_cycles);
  RUN_TEST(test_easing_changes_progress_on_all_axes);
  RUN_TEST(test_unknown_kinds_of_keyframe_are_ignored);
  RUN_TEST(test_deleting_an_empty_track_leaves_other_tracks_alone);
  RUN_TEST(test_round_trip_preserves_metadata_and_channel_values);
  RUN_TEST(test_name_can_be_replaced_with_part_of_itself);
  RUN_TEST(test_keyframe_growth_and_deletion_preserve_other_pointers);
  return UNITY_END();
}
