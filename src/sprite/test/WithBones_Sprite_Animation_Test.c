#include "unity.h"
#include "JSON_test_helpers.h"
#include "WithBones_Sprite_Animation.h"

typedef WithBones_Sprite_Animation_Keyframe Key;
typedef WithBones_Sprite_Animation_Frame Frame;
static WithBones_Sprite_Animation *clip, *copy;
static const WithBones_Animation_Keyframe_Type translation = WithBones_Animation_Keyframe_Type_Translation;

void setUp(void)
{
    clip = WithBones_Sprite_Animation_alloc();
    copy = WithBones_Sprite_Animation_alloc();
    TEST_ASSERT_NOT_NULL(clip);
    TEST_ASSERT_NOT_NULL(copy);
}

void tearDown(void)
{
    copy = WithBones_Sprite_Animation_free(copy);
    clip = WithBones_Sprite_Animation_free(clip);
    TEST_ASSERT_NULL(clip);
}

static void test_closest_keyframe_on_each_side_of_midpoint(void)
{
    TEST_ASSERT_EQUAL_INT(0, WithBones_Sprite_Animation_keyframeCount(clip));
    TEST_ASSERT_NULL(WithBones_Sprite_Animation_closestKeyframe(clip, translation, 0));
    Key *first = WithBones_Sprite_Animation_newKeyframe(clip, translation, 0);
    TEST_ASSERT_EQUAL_INT(1, WithBones_Sprite_Animation_keyframeCount(clip));
    Key *last = WithBones_Sprite_Animation_newKeyframe(clip, translation, 2);
    TEST_ASSERT_EQUAL_INT(2, WithBones_Sprite_Animation_keyframeCount(clip));
    TEST_ASSERT_EQUAL_FLOAT(0, first->time);
    TEST_ASSERT_EQUAL_FLOAT(2, last->time);
    TEST_ASSERT_EQUAL_PTR(first, WithBones_Sprite_Animation_closestKeyframe(clip, translation, 0.5f));
    TEST_ASSERT_EQUAL_PTR(last, WithBones_Sprite_Animation_closestKeyframe(clip, translation, 1.5f));
}

static void test_reset_discards_name_length_and_tracks(void)
{
    TEST_ASSERT_EQUAL_STRING("Unnamed Animation", WithBones_Sprite_Animation_getName(clip));
    WithBones_Sprite_Animation_setName(clip, "Name 1");
    TEST_ASSERT_EQUAL_STRING("Name 1", WithBones_Sprite_Animation_getName(clip));
    WithBones_Sprite_Animation_setName(clip, "The Second Name");
    TEST_ASSERT_EQUAL_STRING("The Second Name", WithBones_Sprite_Animation_getName(clip));
    WithBones_Sprite_Animation_newKeyframe(clip, translation, 0);
    WithBones_Sprite_Animation_setLength(clip, 23.54f);
    TEST_ASSERT_EQUAL_FLOAT(23.54f, WithBones_Sprite_Animation_getLength(clip));
    WithBones_Sprite_Animation_reset(clip);
    TEST_ASSERT_EQUAL_FLOAT(2, WithBones_Sprite_Animation_getLength(clip));
    TEST_ASSERT_EQUAL_INT(0, WithBones_Sprite_Animation_keyframeCount(clip));
    TEST_ASSERT_EQUAL_STRING("Unnamed Animation", WithBones_Sprite_Animation_getName(clip));
}

// Give every channel a distinct range to catch swapped or mixed tracks.
static void add_tracks(void)
{
    for (int i = 0; i < WithBones_Animation_Keyframe_Type_Size; i++) {
        WithBones_Sprite_Animation_newKeyframe(clip, i, 0)->x = 10 * i;
        WithBones_Sprite_Animation_newKeyframe(clip, i, 2)->x = 10 * i + 1;
    }
}

static void assert_tracks(WithBones_Sprite_Animation *animation, float time, float fraction)
{
    Frame values[WithBones_Animation_Keyframe_Type_Size];
    WithBones_Sprite_Animation_updateCurrentFrame(animation, values, time);
    for (int i = 0; i < WithBones_Animation_Keyframe_Type_Size; i++)
        TEST_ASSERT_EQUAL_FLOAT(10 * i + fraction, values[i].x);
}

static void test_nonlooping_tracks_hold_their_endpoints(void)
{
    add_tracks();
    WithBones_Sprite_Animation_setLooping(clip, false);
    TEST_ASSERT_FALSE(WithBones_Sprite_Animation_getLooping(clip));
    assert_tracks(clip, -1, 0);
    assert_tracks(clip, 0, 0);
    assert_tracks(clip, 1, 0.5f);
    assert_tracks(clip, 2, 1);
    assert_tracks(clip, 3, 1);
}

static void test_loop_wraps_at_duration_and_after_multiple_cycles(void)
{
    add_tracks();
    WithBones_Sprite_Animation_setLooping(clip, true);
    TEST_ASSERT_TRUE(WithBones_Sprite_Animation_getLooping(clip));
    assert_tracks(clip, 2, 0);
    assert_tracks(clip, 3, 0.5f);
    assert_tracks(clip, 7, 0.5f);
}

// X travels from 0 to 1, so its value is the fraction of the move completed.
static float progress_at(float time)
{
    Frame values[WithBones_Animation_Keyframe_Type_Size];
    WithBones_Sprite_Animation_updateCurrentFrame(clip, values, time);
    Frame position = values[translation];
    TEST_ASSERT_EQUAL_FLOAT(-2 * position.x, position.y);
    TEST_ASSERT_EQUAL_FLOAT(4 * position.x, position.z);
    return position.x;
}

static void test_easing_changes_progress_on_all_axes(void)
{
    Key *first = WithBones_Sprite_Animation_newKeyframe(clip, translation, 0);
    Key *last = WithBones_Sprite_Animation_newKeyframe(clip, translation, 1);
    last->x = 1;
    last->y = -2;
    last->z = 4;

    TEST_ASSERT_EQUAL_FLOAT(0.25f, progress_at(0.25f));

    first->easeOut = true;
    TEST_ASSERT_LESS_THAN_FLOAT(0.25f, progress_at(0.25f));

    last->easeIn = true;
    TEST_ASSERT_LESS_THAN_FLOAT(0.25f, progress_at(0.25f));
    TEST_ASSERT_GREATER_THAN_FLOAT(0.75f, progress_at(0.75f));

    first->easeOut = false;
    TEST_ASSERT_GREATER_THAN_FLOAT(0.25f, progress_at(0.25f));
}

static void test_deleting_an_empty_track_leaves_other_tracks_alone(void)
{
    add_tracks();
    TEST_ASSERT_EQUAL_INT(12, WithBones_Sprite_Animation_keyframeCount(clip));
    WithBones_Sprite_Animation_deleteKeyframe(clip, translation, 2);
    TEST_ASSERT_EQUAL_INT(11, WithBones_Sprite_Animation_keyframeCount(clip));
    Key *remaining = WithBones_Sprite_Animation_closestKeyframe(clip, translation, 1.5f);
    TEST_ASSERT_NOT_NULL(remaining);
    TEST_ASSERT_EQUAL_FLOAT(0, remaining->time);
    WithBones_Sprite_Animation_deleteKeyframe(clip, translation, 0);
    TEST_ASSERT_EQUAL_INT(10, WithBones_Sprite_Animation_keyframeCount(clip));
    WithBones_Sprite_Animation_deleteKeyframe(clip, translation, 0);
    TEST_ASSERT_EQUAL_INT(10, WithBones_Sprite_Animation_keyframeCount(clip));
}

static void test_round_trip_preserves_metadata_and_channel_values(void)
{
    add_tracks();
    WithBones_Sprite_Animation_setName(clip, "walk");
    WithBones_Sprite_Animation_setLength(clip, 3);
    WithBones_Sprite_Animation_setLooping(clip, true);
    ROUND_TRIP(WithBones_Sprite_Animation, clip, copy);
    TEST_ASSERT_EQUAL_STRING("walk", WithBones_Sprite_Animation_getName(copy));
    TEST_ASSERT_TRUE(WithBones_Sprite_Animation_getLooping(copy));
    TEST_ASSERT_EQUAL_FLOAT(3, WithBones_Sprite_Animation_getLength(copy));
    TEST_ASSERT_EQUAL_INT(12, WithBones_Sprite_Animation_keyframeCount(copy));
    assert_tracks(copy, 0, 0);
    assert_tracks(copy, 2, 1);
}

static void test_name_can_be_replaced_with_part_of_itself(void)
{
    WithBones_Sprite_Animation_setName(clip, "dino walk");
    WithBones_Sprite_Animation_setName(clip, WithBones_Sprite_Animation_getName(clip) + 5);
    TEST_ASSERT_EQUAL_STRING("walk", WithBones_Sprite_Animation_getName(clip));
}

static void test_keyframe_growth_and_deletion_preserve_other_pointers(void)
{
    WithBones_Sprite_Animation_setLength(clip, 20);
    Key *keys[20];
    for (int i = 0; i < 20; i++) {
        keys[i] = WithBones_Sprite_Animation_newKeyframe(clip, translation, i);
        TEST_ASSERT_NOT_NULL(keys[i]);
    }
    WithBones_Sprite_Animation_deleteKeyframe(clip, translation, 7);
    TEST_ASSERT_EQUAL_INT(19, WithBones_Sprite_Animation_keyframeCount(clip));
    for (int i = 0; i < 20; i++)
        if (i != 7)
            TEST_ASSERT_EQUAL_PTR(keys[i], WithBones_Sprite_Animation_closestKeyframe(clip, translation, i));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_closest_keyframe_on_each_side_of_midpoint);
    RUN_TEST(test_reset_discards_name_length_and_tracks);
    RUN_TEST(test_nonlooping_tracks_hold_their_endpoints);
    RUN_TEST(test_loop_wraps_at_duration_and_after_multiple_cycles);
    RUN_TEST(test_easing_changes_progress_on_all_axes);
    RUN_TEST(test_deleting_an_empty_track_leaves_other_tracks_alone);
    RUN_TEST(test_round_trip_preserves_metadata_and_channel_values);
    RUN_TEST(test_name_can_be_replaced_with_part_of_itself);
    RUN_TEST(test_keyframe_growth_and_deletion_preserve_other_pointers);
    return UNITY_END();
}
