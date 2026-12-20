#include "unity.h"
#include "fff.h"
#include <string.h>
#include "WithBones_Sprite_Animation_Keyframe.h"

DEFINE_FFF_GLOBALS;
FAKE_VALUE_FUNC(R_Dictionary *, R_Dictionary_reset, R_Dictionary *);
FAKE_VALUE_FUNC(bool, R_Dictionary_setFloat, R_Dictionary *, const char *, float);
FAKE_VALUE_FUNC(bool, R_Dictionary_setInt, R_Dictionary *, const char *, int);
FAKE_VALUE_FUNC(float, R_Dictionary_getFloat, R_Dictionary *, const char *);
FAKE_VALUE_FUNC(int, R_Dictionary_getInt, R_Dictionary *, const char *);

// Only the pointer identity matters to the fakes.
struct R_Dictionary { int unused; };
static R_Dictionary dictionary;

static const char *rejected_field;
static bool rejected;

static bool accept_write(R_Dictionary *target, const char *field)
{
    TEST_ASSERT_EQUAL_PTR(&dictionary, target);
    TEST_ASSERT_FALSE_MESSAGE(rejected, "Serialization continued after a failed write");
    rejected = strcmp(field, rejected_field) == 0;
    return !rejected;
}

static bool write_float(R_Dictionary *target, const char *field, float value)
{
    if (strcmp(field, "x") == 0)
        TEST_ASSERT_EQUAL_FLOAT(1.25f, value);
    return accept_write(target, field);
}

static bool write_int(R_Dictionary *target, const char *field, int value)
{
    (void)value;
    return accept_write(target, field);
}

void setUp(void)
{
    RESET_FAKE(R_Dictionary_reset);
    RESET_FAKE(R_Dictionary_setFloat);
    RESET_FAKE(R_Dictionary_setInt);
    RESET_FAKE(R_Dictionary_getFloat);
    RESET_FAKE(R_Dictionary_getInt);
    FFF_RESET_HISTORY();
    R_Dictionary_reset_fake.return_val = &dictionary;
    R_Dictionary_setFloat_fake.custom_fake = write_float;
    R_Dictionary_setInt_fake.custom_fake = write_int;
    rejected = false;
}

void tearDown(void) {}

static void fail_write(const char *field)
{
    WithBones_Sprite_Animation_Keyframe key = {.x = 1.25f};
    rejected_field = field;
    R_Dictionary *result = WithBones_Sprite_Animation_Keyframe_toWhit(&key, &dictionary);

    TEST_ASSERT_TRUE_MESSAGE(rejected, "Expected field was never written");
    TEST_ASSERT_NULL(result);
    TEST_ASSERT_EQUAL_UINT(1, R_Dictionary_reset_fake.call_count);
}

static void test_stops_on_failed_x_write(void) { fail_write("x"); }
static void test_stops_on_failed_y_write(void) { fail_write("y"); }
static void test_stops_on_failed_z_write(void) { fail_write("z"); }
static void test_stops_on_failed_time_write(void) { fail_write("time"); }
static void test_stops_on_failed_active_write(void) { fail_write("active"); }
static void test_stops_on_failed_easeIn_write(void) { fail_write("easeIn"); }
static void test_stops_on_failed_easeOut_write(void) { fail_write("easeOut"); }
static void test_stops_on_failed_type_write(void) { fail_write("type"); }

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_stops_on_failed_x_write);
    RUN_TEST(test_stops_on_failed_y_write);
    RUN_TEST(test_stops_on_failed_z_write);
    RUN_TEST(test_stops_on_failed_time_write);
    RUN_TEST(test_stops_on_failed_active_write);
    RUN_TEST(test_stops_on_failed_easeIn_write);
    RUN_TEST(test_stops_on_failed_easeOut_write);
    RUN_TEST(test_stops_on_failed_type_write);
    return UNITY_END();
}
