#include "unity.h"
#include "json_test_helpers.h"
#include <stdio.h>
#include "animation_controller.h"

static wb_animation_controller_t *controller, *copy;
static const wb_keyframe_type_t translation = WB_KEYFRAME_TYPE_TRANSLATION;

void setUp(void)
{
    controller = wb_animation_controller_alloc();
    copy = wb_animation_controller_alloc();
    TEST_ASSERT_NOT_NULL(controller);
    TEST_ASSERT_NOT_NULL(copy);
}

void tearDown(void)
{
    copy = wb_animation_controller_free(copy);
    controller = wb_animation_controller_free(controller);
    TEST_ASSERT_NULL(controller);
}

static wb_animation_t *add_track(const char *name, float start)
{
    wb_animation_t *clip = wb_animation_controller_new_animation(controller, name);
    wb_animation_new_keyframe(clip, translation, 0)->x = start;
    wb_animation_new_keyframe(clip, translation, 2)->x = start + 1;
    return clip;
}

static void test_lookup_and_reset(void)
{
    TEST_ASSERT_EQUAL_INT(0, wb_animation_controller_animation_count(controller));
    wb_animation_t *first = add_track("walk", 1);
    TEST_ASSERT_EQUAL_INT(1, wb_animation_controller_animation_count(controller));
    wb_animation_t *second = add_track("run", 2);
    TEST_ASSERT_EQUAL_INT(2, wb_animation_controller_animation_count(controller));
    TEST_ASSERT_EQUAL_PTR(first, wb_animation_controller_get_animation(controller, "walk"));
    TEST_ASSERT_EQUAL_PTR(second, wb_animation_controller_get_animation(controller, "run"));
    TEST_ASSERT_EQUAL_STRING("run", wb_animation_get_name(second));
    TEST_ASSERT_NULL(wb_animation_controller_get_animation(controller, "missing"));
    wb_animation_controller_reset(controller);
    TEST_ASSERT_EQUAL_INT(0, wb_animation_controller_animation_count(controller));
    TEST_ASSERT_NOT_NULL(add_track("walk", 1));
}

static void test_selections_can_be_removed_or_replaced(void)
{
    add_track("walk", 1);
    add_track("run", 2);
    TEST_ASSERT_EQUAL_INT(0, wb_animation_controller_selection_count(controller));
    wb_animation_controller_reset_selection(controller, "walk");
    TEST_ASSERT_EQUAL_INT(1, wb_animation_controller_selection_count(controller));
    wb_animation_controller_add_selection(controller, "run", 0);
    TEST_ASSERT_EQUAL_INT(2, wb_animation_controller_selection_count(controller));
    wb_animation_controller_remove_selection(controller, "missing");
    TEST_ASSERT_EQUAL_INT(2, wb_animation_controller_selection_count(controller));
    wb_animation_controller_remove_selection(controller, "run");
    TEST_ASSERT_EQUAL_INT(1, wb_animation_controller_selection_count(controller));
    wb_animation_controller_add_selection(controller, "run", 0);
    wb_animation_controller_reset_selection(controller, "walk");
    TEST_ASSERT_EQUAL_INT(1, wb_animation_controller_selection_count(controller));
}

static void assert_translation(float time, float expected)
{
    wb_frame_t values[WB_KEYFRAME_TYPE_COUNT];
    wb_animation_controller_update_current_frame(controller, values, time);
    TEST_ASSERT_EQUAL_FLOAT(expected, values[translation].x);
}

static void test_duplicate_selection_preserves_pose_and_original_offset(void)
{
    add_track("walk", 1);
    add_track("run", 2);
    wb_animation_controller_add_selection(controller, "walk", 1);
    wb_animation_controller_add_selection(controller, "run", 0);
    wb_animation_controller_add_selection(controller, "walk", 1);
    wb_animation_controller_add_selection(controller, "walk", 0);
    TEST_ASSERT_EQUAL_INT(2, wb_animation_controller_selection_count(controller));
    assert_translation(0, 3.5f);

    wb_animation_controller_remove_selection(controller, "walk");
    assert_translation(0, 2);
    wb_animation_controller_add_selection(controller, "walk", 0);
    assert_translation(0, 3);
}

static void test_offsets_affect_only_the_selected_track(void)
{
    add_track("walk", 1);
    add_track("run", 2);
    wb_animation_controller_reset_selection(controller, "walk");
    wb_animation_controller_add_selection(controller, "run", 0);
    assert_translation(0, 3);
    assert_translation(1, 4);
    wb_animation_controller_reset_selection(controller, "walk");
    wb_animation_controller_add_selection(controller, "run", 1);
    assert_translation(0, 3.5f);
    assert_translation(1, 4.5f);
}

static void test_scale_colour_and_alpha_multiply(void)
{
    wb_animation_t *a = add_track("walk", 1);
    wb_animation_t *b = add_track("run", 2);
    const int channels[] = {WB_KEYFRAME_TYPE_SCALE,
                            WB_KEYFRAME_TYPE_COLOUR,
                            WB_KEYFRAME_TYPE_ALPHA};
    for (int i = 0; i < 3; i++) {
        wb_animation_new_keyframe(a, channels[i], 0)->x = 0.5f;
        wb_animation_new_keyframe(b, channels[i], 0)->x = 0.25f;
    }
    wb_animation_controller_add_selection(controller, "walk", 0);
    wb_animation_controller_add_selection(controller, "run", 0);
    wb_frame_t values[WB_KEYFRAME_TYPE_COUNT];
    wb_animation_controller_update_current_frame(controller, values, 0);
    for (int i = 0; i < 3; i++)
        TEST_ASSERT_EQUAL_FLOAT(0.125f, values[channels[i]].x);
}

static void test_round_trip_preserves_both_named_tracks(void)
{
    const char *names[] = {"walk", "run"};
    add_track(names[0], 1);
    add_track(names[1], 2);
    ROUND_TRIP(wb_animation_controller, controller, copy);
    TEST_ASSERT_NULL(wb_animation_controller_get_animation(copy, "missing"));
    for (int i = 0; i < 2; i++) {
        wb_animation_t *clip = wb_animation_controller_get_animation(copy, names[i]);
        TEST_ASSERT_NOT_NULL(clip);
        for (int j = 0; j < 2; j++) {
            wb_keyframe_t *key =
                wb_animation_closest_keyframe(clip, translation, 2 * j);
            TEST_ASSERT_NOT_NULL(key);
            TEST_ASSERT_EQUAL_FLOAT(1 + i + j, key->x);
        }
    }
}

static void test_growing_and_removing_selections_keeps_other_tracks_active(void)
{
    wb_animation_t *first = add_track("first", 1);
    wb_animation_controller_add_selection(controller, "first", 0);
    char name[32];
    for (int i = 2; i <= 10; i++) {
        snprintf(name, sizeof(name), "track%d", i);
        add_track(name, i);
        wb_animation_controller_add_selection(controller, name, 0);
    }
    TEST_ASSERT_EQUAL_PTR(first, wb_animation_controller_get_animation(controller, "first"));
    assert_translation(0, 55);
    wb_animation_controller_remove_selection(controller, "track5");
    TEST_ASSERT_EQUAL_INT(9, wb_animation_controller_selection_count(controller));
    assert_translation(0, 50);
    wb_animation_controller_reset(controller);
    TEST_ASSERT_EQUAL_INT(0, wb_animation_controller_selection_count(controller));
    assert_translation(0, 0);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_lookup_and_reset);
    RUN_TEST(test_selections_can_be_removed_or_replaced);
    RUN_TEST(test_duplicate_selection_preserves_pose_and_original_offset);
    RUN_TEST(test_offsets_affect_only_the_selected_track);
    RUN_TEST(test_scale_colour_and_alpha_multiply);
    RUN_TEST(test_round_trip_preserves_both_named_tracks);
    RUN_TEST(test_growing_and_removing_selections_keeps_other_tracks_active);
    return UNITY_END();
}
