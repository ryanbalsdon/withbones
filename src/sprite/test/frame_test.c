#include "unity.h"
#include <withbones/frame.h>

static wb_frame_t *frame;

void setUp(void)
{
    frame = wb_frame_alloc();
    TEST_ASSERT_NOT_NULL(frame);
}

void tearDown(void)
{
    frame = wb_frame_free(frame);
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
    *frame = (wb_frame_t){1, -2, 3};
    wb_frame_t *result = wb_frame_reset(frame);

    TEST_ASSERT_EQUAL_PTR(frame, result);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->x);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->y);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->z);
}

static void test_add_combines_all_axes(void)
{
    *frame = (wb_frame_t){1, -2, 3};
    wb_frame_t offset = {4, 0.5f, -3};
    wb_frame_add_frame(frame, &offset);

    TEST_ASSERT_EQUAL_FLOAT(5, frame->x);
    TEST_ASSERT_EQUAL_FLOAT(-1.5f, frame->y);
    TEST_ASSERT_EQUAL_FLOAT(0, frame->z);
}

static void test_scale_multiplies_each_axis(void)
{
    *frame = (wb_frame_t){1, -2, 3};
    wb_frame_t factors = {-2, 0, 0.5f};
    wb_frame_scale_frame(frame, &factors);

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
