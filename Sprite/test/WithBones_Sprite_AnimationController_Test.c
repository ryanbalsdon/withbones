#include "unity.h"
#include "JSON_test_helpers.h"
#include <stdio.h>
#include "WithBones_Sprite_AnimationController.h"

typedef WithBones_Sprite_AnimationController Controller;
typedef WithBones_Sprite_Animation Animation;
typedef WithBones_Sprite_Animation_Frame Frame;
static Controller *controller, *copy;
static const WithBones_Animation_Keyframe_Type translation = WithBones_Animation_Keyframe_Type_Translation;

void setUp(void)
{
    controller = WithBones_Sprite_AnimationController_alloc();
    copy = WithBones_Sprite_AnimationController_alloc();
    TEST_ASSERT_NOT_NULL(controller);
    TEST_ASSERT_NOT_NULL(copy);
}

void tearDown(void)
{
    copy = WithBones_Sprite_AnimationController_free(copy);
    controller = WithBones_Sprite_AnimationController_free(controller);
    TEST_ASSERT_NULL(controller);
}

static Animation *add_track(const char *name, float start)
{
    Animation *clip = WithBones_Sprite_AnimationController_newAnimation(controller, name);
    WithBones_Sprite_Animation_newKeyframe(clip, translation, 0)->x = start;
    WithBones_Sprite_Animation_newKeyframe(clip, translation, 2)->x = start + 1;
    return clip;
}

static void test_lookup_and_reset(void)
{
    TEST_ASSERT_EQUAL_INT(0, WithBones_Sprite_AnimationController_animationCount(controller));
    Animation *first = add_track("walk", 1);
    TEST_ASSERT_EQUAL_INT(1, WithBones_Sprite_AnimationController_animationCount(controller));
    Animation *second = add_track("run", 2);
    TEST_ASSERT_EQUAL_INT(2, WithBones_Sprite_AnimationController_animationCount(controller));
    TEST_ASSERT_EQUAL_PTR(first, WithBones_Sprite_AnimationController_getAnimation(controller, "walk"));
    TEST_ASSERT_EQUAL_PTR(second, WithBones_Sprite_AnimationController_getAnimation(controller, "run"));
    TEST_ASSERT_EQUAL_STRING("run", WithBones_Sprite_Animation_getName(second));
    TEST_ASSERT_NULL(WithBones_Sprite_AnimationController_getAnimation(controller, "missing"));
    WithBones_Sprite_AnimationController_reset(controller);
    TEST_ASSERT_EQUAL_INT(0, WithBones_Sprite_AnimationController_animationCount(controller));
    TEST_ASSERT_NOT_NULL(add_track("walk", 1));
}

static void test_selections_can_be_removed_or_replaced(void)
{
    add_track("walk", 1);
    add_track("run", 2);
    TEST_ASSERT_EQUAL_INT(0, WithBones_Sprite_AnimationController_selectionCount(controller));
    WithBones_Sprite_AnimationController_resetSelection(controller, "walk");
    TEST_ASSERT_EQUAL_INT(1, WithBones_Sprite_AnimationController_selectionCount(controller));
    WithBones_Sprite_AnimationController_addSelection(controller, "run", 0);
    TEST_ASSERT_EQUAL_INT(2, WithBones_Sprite_AnimationController_selectionCount(controller));
    WithBones_Sprite_AnimationController_removeSelection(controller, "missing");
    TEST_ASSERT_EQUAL_INT(2, WithBones_Sprite_AnimationController_selectionCount(controller));
    WithBones_Sprite_AnimationController_removeSelection(controller, "run");
    TEST_ASSERT_EQUAL_INT(1, WithBones_Sprite_AnimationController_selectionCount(controller));
    WithBones_Sprite_AnimationController_addSelection(controller, "run", 0);
    WithBones_Sprite_AnimationController_resetSelection(controller, "walk");
    TEST_ASSERT_EQUAL_INT(1, WithBones_Sprite_AnimationController_selectionCount(controller));
}

static void assert_translation(float time, float expected)
{
    Frame values[WithBones_Animation_Keyframe_Type_Size];
    WithBones_Sprite_AnimationController_updateCurrentFrame(controller, values, time);
    TEST_ASSERT_EQUAL_FLOAT(expected, values[translation].x);
}

static void test_duplicate_selection_preserves_pose_and_original_offset(void)
{
    add_track("walk", 1);
    add_track("run", 2);
    WithBones_Sprite_AnimationController_addSelection(controller, "walk", 1);
    WithBones_Sprite_AnimationController_addSelection(controller, "run", 0);
    WithBones_Sprite_AnimationController_addSelection(controller, "walk", 1);
    WithBones_Sprite_AnimationController_addSelection(controller, "walk", 0);
    TEST_ASSERT_EQUAL_INT(2, WithBones_Sprite_AnimationController_selectionCount(controller));
    assert_translation(0, 3.5f);

    WithBones_Sprite_AnimationController_removeSelection(controller, "walk");
    assert_translation(0, 2);
    WithBones_Sprite_AnimationController_addSelection(controller, "walk", 0);
    assert_translation(0, 3);
}

static void test_offsets_affect_only_the_selected_track(void)
{
    add_track("walk", 1);
    add_track("run", 2);
    WithBones_Sprite_AnimationController_resetSelection(controller, "walk");
    WithBones_Sprite_AnimationController_addSelection(controller, "run", 0);
    assert_translation(0, 3);
    assert_translation(1, 4);
    WithBones_Sprite_AnimationController_resetSelection(controller, "walk");
    WithBones_Sprite_AnimationController_addSelection(controller, "run", 1);
    assert_translation(0, 3.5f);
    assert_translation(1, 4.5f);
}

static void test_scale_colour_and_alpha_multiply(void)
{
    Animation *a = add_track("walk", 1);
    Animation *b = add_track("run", 2);
    const int channels[] = {WithBones_Animation_Keyframe_Type_Scale,
                            WithBones_Animation_Keyframe_Type_Colour,
                            WithBones_Animation_Keyframe_Type_Alpha};
    for (int i = 0; i < 3; i++) {
        WithBones_Sprite_Animation_newKeyframe(a, channels[i], 0)->x = 0.5f;
        WithBones_Sprite_Animation_newKeyframe(b, channels[i], 0)->x = 0.25f;
    }
    WithBones_Sprite_AnimationController_addSelection(controller, "walk", 0);
    WithBones_Sprite_AnimationController_addSelection(controller, "run", 0);
    Frame values[WithBones_Animation_Keyframe_Type_Size];
    WithBones_Sprite_AnimationController_updateCurrentFrame(controller, values, 0);
    for (int i = 0; i < 3; i++)
        TEST_ASSERT_EQUAL_FLOAT(0.125f, values[channels[i]].x);
}

static void test_round_trip_preserves_both_named_tracks(void)
{
    const char *names[] = {"walk", "run"};
    add_track(names[0], 1);
    add_track(names[1], 2);
    ROUND_TRIP(WithBones_Sprite_AnimationController, controller, copy);
    TEST_ASSERT_NULL(WithBones_Sprite_AnimationController_getAnimation(copy, "missing"));
    for (int i = 0; i < 2; i++) {
        Animation *clip = WithBones_Sprite_AnimationController_getAnimation(copy, names[i]);
        TEST_ASSERT_NOT_NULL(clip);
        for (int j = 0; j < 2; j++) {
            WithBones_Sprite_Animation_Keyframe *key =
                WithBones_Sprite_Animation_closestKeyframe(clip, translation, 2 * j);
            TEST_ASSERT_NOT_NULL(key);
            TEST_ASSERT_EQUAL_FLOAT(1 + i + j, key->x);
        }
    }
}

static void test_growing_and_removing_selections_keeps_other_tracks_active(void)
{
    Animation *first = add_track("first", 1);
    WithBones_Sprite_AnimationController_addSelection(controller, "first", 0);
    char name[32];
    for (int i = 2; i <= 10; i++) {
        snprintf(name, sizeof(name), "track%d", i);
        add_track(name, i);
        WithBones_Sprite_AnimationController_addSelection(controller, name, 0);
    }
    TEST_ASSERT_EQUAL_PTR(first, WithBones_Sprite_AnimationController_getAnimation(controller, "first"));
    assert_translation(0, 55);
    WithBones_Sprite_AnimationController_removeSelection(controller, "track5");
    TEST_ASSERT_EQUAL_INT(9, WithBones_Sprite_AnimationController_selectionCount(controller));
    assert_translation(0, 50);
    WithBones_Sprite_AnimationController_reset(controller);
    TEST_ASSERT_EQUAL_INT(0, WithBones_Sprite_AnimationController_selectionCount(controller));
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
