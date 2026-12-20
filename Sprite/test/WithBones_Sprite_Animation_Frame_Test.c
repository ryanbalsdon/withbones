#include "unity.h"
#include "WithBones_Sprite_Animation_Frame.h"

typedef WithBones_Sprite_Animation_Frame Frame;
static Frame *frame;

void setUp(void)
{
    frame = WithBones_Sprite_Animation_Frame_alloc();
    TEST_ASSERT_NOT_NULL(frame);
}

void tearDown(void)
{
    frame = WithBones_Sprite_Animation_Frame_free(frame);
    TEST_ASSERT_NULL(frame);
}

static void test_new_frame_is_zero(void)
{
    TEST_ASSERT_EQUAL_FLOAT(0, frame->x);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->y);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->z);
}

static void test_reset_clears_all_axes_in_place(void)
{
    *frame = (Frame){1, -2, 3};
    Frame *result = WithBones_Sprite_Animation_Frame_reset(frame);

    TEST_ASSERT_EQUAL_PTR(frame, result);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->x);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->y);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->z);
}

static void test_add_combines_all_axes(void)
{
    *frame = (Frame){1, -2, 3};
    Frame offset = {4, 0.5f, -3};
    WithBones_Sprite_Animation_Frame_addFrame(frame, &offset);

    TEST_ASSERT_EQUAL_FLOAT(5, frame->x);
    TEST_ASSERT_EQUAL_FLOAT(-1.5f, frame->y);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->z);
}

static void test_scale_multiplies_each_axis(void)
{
    *frame = (Frame){1, -2, 3};
    Frame factors = {-2, 0, 0.5f};
    WithBones_Sprite_Animation_Frame_scaleFrame(frame, &factors);

    TEST_ASSERT_EQUAL_FLOAT(-2, frame->x);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->y);
    TEST_ASSERT_EQUAL_FLOAT(1.5f, frame->z);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_new_frame_is_zero);
    RUN_TEST(test_reset_clears_all_axes_in_place);
    RUN_TEST(test_add_combines_all_axes);
    RUN_TEST(test_scale_multiplies_each_axis);
    return UNITY_END();
}
