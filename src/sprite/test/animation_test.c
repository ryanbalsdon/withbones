#include "unity.h"
#include "animation.h"
#include <math.h>
#include <string.h>

// What one animation gives at different times, and how it is saved.

static wb_animation_t clip;
static wb_keyframes_t keyframes; // all of them are the clip's
static wb_sprite_t* sprite;      // for the tests of saving
static const wb_keyframe_type_t translation = WB_KEYFRAME_TYPE_TRANSLATION;

void setUp(void)
{
  clip = wb_animation_make(0, 0);
  sprite = wb_sprite_alloc();
  wb_sprite_add_layer(sprite, "body", NULL);
}

void tearDown(void)
{
  sprite = wb_sprite_free(sprite);
  wb_keyframes_free(&keyframes);
}

// The pointer only lasts until the next few are added.
static wb_keyframe_t* add_keyframe(int type, float time)
{
  TEST_ASSERT_TRUE(
      wb_keyframes_add(&keyframes, (wb_keyframe_t){.type = type, .time = time, .easing = WB_EASING_LINEAR}));
  wb_animation_grow_keyframes(&clip);
  return wb_keyframes_at(&keyframes, wb_keyframes_count(&keyframes) - 1);
}

static void test_name_and_length_can_be_changed(void)
{
  TEST_ASSERT_EQUAL_STRING("Unnamed Animation", wb_animation_get_name(&clip));
  wb_animation_set_name(&clip, "Name 1");
  TEST_ASSERT_EQUAL_STRING("Name 1", wb_animation_get_name(&clip));
  wb_animation_set_name(&clip, "The Second Name");
  TEST_ASSERT_EQUAL_STRING("The Second Name", wb_animation_get_name(&clip));
  TEST_ASSERT_EQUAL_FLOAT(2, wb_animation_get_length(&clip));
  wb_animation_set_length(&clip, 23.54f);
  TEST_ASSERT_EQUAL_FLOAT(23.54f, wb_animation_get_length(&clip));
}

// Give every channel a distinct range to catch swapped or mixed tracks.
static void add_tracks(void)
{
  for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++)
  {
    add_keyframe(i, 0)->x = 10 * i;
    add_keyframe(i, 2)->x = 10 * i + 1;
  }
}

static void assert_tracks(wb_animation_t* animation, float time, float fraction)
{
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(animation, &keyframes, time, values);
  for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++)
    TEST_ASSERT_EQUAL_FLOAT(10 * i + fraction, values[i].x);
}

static void assert_x(float expected, float time)
{
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(&clip, &keyframes, time, values);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, expected, values[translation].x);
}

static void test_nonlooping_tracks_hold_their_endpoints(void)
{
  add_tracks();
  wb_animation_set_looping(&clip, false);
  assert_tracks(&clip, 0, 0);
  assert_tracks(&clip, 1, 0.5f);
  assert_tracks(&clip, 2, 1);
  assert_tracks(&clip, 3, 1);
}

static void test_loop_wraps_at_duration_and_after_multiple_cycles(void)
{
  add_tracks();
  wb_animation_set_looping(&clip, true);
  assert_tracks(&clip, 2, 0);
  assert_tracks(&clip, 3, 0.5f);
  assert_tracks(&clip, 7, 0.5f);
}

// X travels from 0 to 1, so its value is the fraction of the move completed.
static float progress_at(float time)
{
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(&clip, &keyframes, time, values);
  wb_vertex_t position = values[translation];
  TEST_ASSERT_EQUAL_FLOAT(-2 * position.x, position.y);
  TEST_ASSERT_EQUAL_FLOAT(4 * position.x, position.z);
  return position.x;
}

static void test_easing_changes_progress_on_all_axes(void)
{
  wb_keyframe_t* first = add_keyframe(translation, 0);
  wb_keyframe_t* last = add_keyframe(translation, 1);
  last->x = 1;
  last->y = -2;
  last->z = 4;

  TEST_ASSERT_EQUAL_FLOAT(0.25f, progress_at(0.25f));

  first->easing = WB_EASING_IN_SINE;
  TEST_ASSERT_LESS_THAN_FLOAT(0.25f, progress_at(0.25f));
  TEST_ASSERT_LESS_THAN_FLOAT(0.75f, progress_at(0.75f));

  first->easing = WB_EASING_IN_OUT_SINE;
  TEST_ASSERT_LESS_THAN_FLOAT(0.25f, progress_at(0.25f));
  TEST_ASSERT_GREATER_THAN_FLOAT(0.75f, progress_at(0.75f));

  first->easing = WB_EASING_OUT_SINE;
  TEST_ASSERT_GREATER_THAN_FLOAT(0.25f, progress_at(0.25f));
  TEST_ASSERT_GREATER_THAN_FLOAT(0.75f, progress_at(0.75f));
}

static void test_unknown_kinds_of_keyframe_are_ignored(void)
{
  add_keyframe(WB_KEYFRAME_TYPE_COUNT, 0)->x = 5;
  add_keyframe(-1, 0)->x = 5;
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(&clip, &keyframes, 0, values);
  TEST_ASSERT_EQUAL_FLOAT(0, values[WB_KEYFRAME_TYPE_TRANSLATION].x);
  TEST_ASSERT_EQUAL_FLOAT(1, values[WB_KEYFRAME_TYPE_SCALE].x);
}

static float body_x(float time)
{
  wb_sprite_set_time(sprite, time);
  wb_sprite_render_to_mesh(sprite);
  return wb_layer_get_matrix(wb_sprite_get_layer(sprite, "body"))->m41;
}

static void reload(char text[4096])
{
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, 4096) > 0);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  wb_sprite_reset_animation_selection(sprite, "walk");
}

static void test_easing_survives_a_reload(void)
{
  wb_sprite_add_animation(sprite, "walk", "body");
  wb_sprite_add_keyframe(sprite, "walk", "body",
                         (wb_keyframe_t){.type = translation, .easing = WB_EASING_IN_SINE});
  wb_sprite_add_keyframe(sprite, "walk", "body", (wb_keyframe_t){.type = translation, .time = 1, .x = 1});
  wb_sprite_reset_animation_selection(sprite, "walk");
  float before = body_x(0.25f);
  TEST_ASSERT_LESS_THAN_FLOAT(0.25f, before);
  char text[4096];
  reload(text);
  TEST_ASSERT_EQUAL_FLOAT(before, body_x(0.25f));
}

static void test_everything_about_an_animation_survives_a_reload(void)
{
  wb_sprite_add_animation(sprite, "walk", "body");
  wb_sprite_set_animation_length(sprite, "walk", 3);
  wb_sprite_set_animation_looping(sprite, "walk", true);
  for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++)
  {
    wb_keyframe_t keyframe = {.type = i, .time = 0.5f * i, .x = 1 + i, .y = 10 + i, .z = 20 + i};
    if (i == WB_KEYFRAME_TYPE_ALPHA) keyframe.x = 0.25f;
    TEST_ASSERT_TRUE(wb_sprite_add_keyframe(sprite, "walk", "body", keyframe));
  }
  char first[4096], second[4096];
  reload(first);
  // The image is one pixel wide and high, and files measure down.
  TEST_ASSERT_NOT_NULL(strstr(first, "{\"time\":0,\"translation\":[1,-10]}"));
  TEST_ASSERT_NOT_NULL(strstr(first, "{\"time\":0.5,\"rotation\":21}"));
  TEST_ASSERT_NOT_NULL(strstr(first, "{\"time\":1,\"pivot\":[3,-12]}"));
  TEST_ASSERT_NOT_NULL(strstr(first, "{\"time\":1.5,\"scale\":[4,13]}"));
  TEST_ASSERT_NOT_NULL(strstr(first, "{\"time\":2,\"alpha\":0.25}"));
  TEST_ASSERT_EQUAL_FLOAT(3, wb_sprite_get_animation_length(sprite, "walk"));
  TEST_ASSERT_EQUAL_FLOAT(body_x(1), body_x(4)); // it still loops
  reload(second);
  TEST_ASSERT_EQUAL_STRING(first, second);
}

static void test_movements_at_the_same_time_are_saved_together(void)
{
  wb_sprite_add_animation(sprite, "walk", "body");
  const wb_keyframe_t keyframes[] = {
      {.type = WB_KEYFRAME_TYPE_SCALE, .time = 1, .x = 2, .y = 3, .easing = WB_EASING_LINEAR},
      {.type = WB_KEYFRAME_TYPE_TRANSLATION, .time = 1, .x = 8, .easing = WB_EASING_LINEAR}, // replaced below
      {.type = WB_KEYFRAME_TYPE_PIVOT, .time = 1, .x = 5}, // eases differently
      {.type = WB_KEYFRAME_TYPE_TRANSLATION, .time = 1, .x = 7, .easing = WB_EASING_LINEAR},
  };
  for (int i = 0; i < 4; i++)
    wb_sprite_add_keyframe(sprite, "walk", "body", keyframes[i]);
  wb_sprite_reset_animation_selection(sprite, "walk");
  float before = body_x(1);
  char text[4096], again[4096];
  reload(text);
  TEST_ASSERT_NOT_NULL(strstr(text,
                              "[{\"time\":1,\"translation\":[7,0],\"scale\":[2,3],\"easing\":\"linear\"},"
                              "{\"time\":1,\"pivot\":[5,0]}]"));
  TEST_ASSERT_EQUAL_FLOAT(before, body_x(1));
  reload(again);
  TEST_ASSERT_EQUAL_STRING(text, again);
}

static void test_movements_at_the_same_time_can_ease_differently(void)
{
  TEST_ASSERT_NOT_NULL(wb_sprite_load(
      sprite, "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"body\"}], \"animations\": "
              "[{\"name\": \"walk\", \"length\": 1, \"looping\": false, \"layers\": {\"body\": ["
              "{\"time\": 0, \"rotation\": 10, \"easing\": \"hold\"},"
              "{\"time\": 0, \"translation\": [0, 0], \"easing\": \"linear\"},"
              "{\"time\": 1, \"rotation\": 50, \"translation\": [8, 0]}]}}]}"));
  char text[4096];
  for (int i = 0; i < 2; i++) // as it was written, and then as it was saved
  {
    wb_sprite_reset_animation_selection(sprite, "walk");
    wb_sprite_set_time(sprite, 0.25f);
    wb_sprite_render_to_mesh(sprite);
    const wb_layer_t* body = wb_sprite_layer_at(sprite, 0);
    TEST_ASSERT_EQUAL_FLOAT(10, wb_layer_get_movement(body, WB_KEYFRAME_TYPE_ROTATION).z);
    TEST_ASSERT_EQUAL_FLOAT(2, wb_layer_get_movement(body, WB_KEYFRAME_TYPE_TRANSLATION).x);
    reload(text);
  }
}

static void test_every_easing_survives_a_reload(void)
{
  wb_sprite_add_animation(sprite, "walk", "body");
  for (int i = 0; i < WB_EASING_COUNT; i++)
    wb_sprite_add_keyframe(sprite, "walk", "body",
                           (wb_keyframe_t){.type = WB_KEYFRAME_TYPE_ROTATION, .time = i, .easing = i});
  char text[4096];
  reload(text);
  TEST_ASSERT_NOT_NULL(strstr(text, "[{\"time\":0,\"rotation\":0},"
                                    "{\"time\":1,\"rotation\":0,\"easing\":\"ease_in_sine\"},"
                                    "{\"time\":2,\"rotation\":0,\"easing\":\"ease_out_sine\"},"
                                    "{\"time\":3,\"rotation\":0,\"easing\":\"linear\"},"
                                    "{\"time\":4,\"rotation\":0,\"easing\":\"hold\"}]"));
  for (int i = 0; i < WB_EASING_COUNT; i++)
    TEST_ASSERT_EQUAL_INT(i, wb_sprite_get_keyframe(sprite, "walk", 0, i).easing);
}

static void test_name_can_be_replaced_with_part_of_itself(void)
{
  wb_animation_set_name(&clip, "dino walk");
  wb_animation_set_name(&clip, wb_animation_get_name(&clip) + 5);
  TEST_ASSERT_EQUAL_STRING("walk", wb_animation_get_name(&clip));
}

static void test_long_animations_use_every_keyframe(void)
{
  wb_animation_set_length(&clip, 20);
  for (int i = 0; i < 20; i++)
    add_keyframe(translation, i)->x = 3 * i;
  for (int i = 0; i < 20; i++)
    assert_x(3 * i, i);
}

static void test_missing_kinds_change_nothing_on_any_axis(void)
{
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(&clip, &keyframes, 0, values);
  TEST_ASSERT_EACH_EQUAL_FLOAT(0, values[WB_KEYFRAME_TYPE_TRANSLATION].data, 3);
  TEST_ASSERT_EACH_EQUAL_FLOAT(0, values[WB_KEYFRAME_TYPE_ROTATION].data, 3);
  TEST_ASSERT_EACH_EQUAL_FLOAT(1, values[WB_KEYFRAME_TYPE_SCALE].data, 3);
}

static void test_nothing_moves_until_the_first_keyframe(void)
{
  wb_animation_set_length(&clip, 4);
  add_keyframe(translation, 1)->x = 10;
  add_keyframe(translation, 3)->x = 20;
  add_keyframe(WB_KEYFRAME_TYPE_SCALE, 1)->x = 5;
  add_keyframe(WB_KEYFRAME_TYPE_ALPHA, 1)->x = 0.5f;
  wb_vertex_t values[WB_KEYFRAME_TYPE_COUNT];
  wb_animation_sample(&clip, &keyframes, 0.999f, values);
  TEST_ASSERT_EQUAL_FLOAT(0, values[translation].x);
  TEST_ASSERT_EQUAL_FLOAT(1, values[WB_KEYFRAME_TYPE_SCALE].x);
  TEST_ASSERT_EQUAL_FLOAT(WB_NO_ALPHA, values[WB_KEYFRAME_TYPE_ALPHA].x);
  wb_animation_sample(&clip, &keyframes, 1, values);
  TEST_ASSERT_EQUAL_FLOAT(10, values[translation].x);
  TEST_ASSERT_EQUAL_FLOAT(5, values[WB_KEYFRAME_TYPE_SCALE].x);
  TEST_ASSERT_EQUAL_FLOAT(0.5f, values[WB_KEYFRAME_TYPE_ALPHA].x);
  assert_x(12.5f, 1.5f);
  assert_x(20, 3.5f);
}

static void test_easing_follows_a_circle(void)
{
  wb_keyframe_t* first = add_keyframe(translation, 0);
  add_keyframe(translation, 1)->x = 1;
  first->easing = WB_EASING_IN_SINE;
  assert_x(1 - sqrtf(3) / 2, 1 / 3.0f);
  first->easing = WB_EASING_OUT_SINE;
  assert_x(0.5f, 1 / 3.0f);
  first->easing = WB_EASING_IN_OUT_SINE;
  assert_x(0.25f, 1 / 3.0f);
}

static void test_hold_jumps_at_the_next_keyframe(void)
{
  wb_keyframe_t* first = add_keyframe(translation, 0);
  first->x = 3;
  first->easing = WB_EASING_HOLD;
  add_keyframe(translation, 1)->x = 5;
  assert_x(3, 0);
  assert_x(3, 0.9999f);
  assert_x(5, 1);
  assert_x(5, 1.5f);
}

static void test_loops_can_be_short_or_empty(void)
{
  add_keyframe(translation, 0)->x = 0;
  add_keyframe(translation, 0.5f)->x = 1;
  wb_animation_set_looping(&clip, true);
  wb_animation_set_length(&clip, 0.5f);
  assert_x(0.5f, 0.75f);
  wb_animation_set_length(&clip, 0);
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
  RUN_TEST(test_easing_survives_a_reload);
  RUN_TEST(test_everything_about_an_animation_survives_a_reload);
  RUN_TEST(test_movements_at_the_same_time_are_saved_together);
  RUN_TEST(test_movements_at_the_same_time_can_ease_differently);
  RUN_TEST(test_every_easing_survives_a_reload);
  RUN_TEST(test_name_can_be_replaced_with_part_of_itself);
  RUN_TEST(test_long_animations_use_every_keyframe);
  RUN_TEST(test_missing_kinds_change_nothing_on_any_axis);
  RUN_TEST(test_nothing_moves_until_the_first_keyframe);
  RUN_TEST(test_easing_follows_a_circle);
  RUN_TEST(test_hold_jumps_at_the_next_keyframe);
  RUN_TEST(test_loops_can_be_short_or_empty);
  return UNITY_END();
}
