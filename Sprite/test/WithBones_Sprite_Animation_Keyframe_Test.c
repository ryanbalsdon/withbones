#include "unity.h"
#include "WithBones_Sprite_Animation_Keyframe.h"

typedef WithBones_Sprite_Animation_Keyframe Keyframe;
static Keyframe *key;
static R_Dictionary *data;

void setUp(void)
{
    key = WithBones_Sprite_Animation_Keyframe_alloc();
    TEST_ASSERT_NOT_NULL(key);
    data = R_Dictionary_alloc();
    TEST_ASSERT_NOT_NULL(data);
}

void tearDown(void)
{
    data = R_Dictionary_free(data);
    key = WithBones_Sprite_Animation_Keyframe_free(key);
    TEST_ASSERT_NULL(key);
}

static void test_reset_restores_active_key_with_no_easing(void)
{
    *key = (Keyframe){.active = 0, .easeIn = 1, .easeOut = 1, .type = 3,
                      .time = 2, .x = -1, .y = 2, .z = 3};
    Keyframe *result = WithBones_Sprite_Animation_Keyframe_reset(key);

    TEST_ASSERT_EQUAL_PTR(key, result);
    TEST_ASSERT_EQUAL_INT(1, key->active);
    TEST_ASSERT_EQUAL_INT(0, key->type);
    TEST_ASSERT_EQUAL_INT(0, key->easeIn);
    TEST_ASSERT_EQUAL_INT(0, key->easeOut);
    TEST_ASSERT_EQUAL_FLOAT(0, key->time);
    TEST_ASSERT_EQUAL_FLOAT(0, key->x);
    TEST_ASSERT_EQUAL_FLOAT(0, key->y);
    TEST_ASSERT_EQUAL_FLOAT(0, key->z);
}

static void test_dictionary_round_trip_preserves_all_fields(void)
{
    *key = (Keyframe){.x = 1, .y = 2, .z = -3, .time = 1.75f,
                      .active = 1, .easeIn = 1, .easeOut = 0,
                      .type = WithBones_Animation_Keyframe_Type_Scale};
    Keyframe copy = {0};
    R_Dictionary *written = WithBones_Sprite_Animation_Keyframe_toWhit(key, data);
    TEST_ASSERT_EQUAL_PTR(data, written);
    Keyframe *read = WithBones_Sprite_Animation_Keyframe_fromWhit(&copy, data);

    TEST_ASSERT_EQUAL_PTR(&copy, read);
    TEST_ASSERT_EQUAL_FLOAT(key->x, copy.x);
    TEST_ASSERT_EQUAL_FLOAT(key->y, copy.y);
    TEST_ASSERT_EQUAL_FLOAT(key->z, copy.z);
    TEST_ASSERT_EQUAL_FLOAT(key->time, copy.time);
    TEST_ASSERT_EQUAL_INT(key->active, copy.active);
    TEST_ASSERT_EQUAL_INT(key->type, copy.type);
    TEST_ASSERT_EQUAL_INT(key->easeIn, copy.easeIn);
    TEST_ASSERT_EQUAL_INT(key->easeOut, copy.easeOut);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_reset_restores_active_key_with_no_easing);
    RUN_TEST(test_dictionary_round_trip_preserves_all_fields);
    return UNITY_END();
}
