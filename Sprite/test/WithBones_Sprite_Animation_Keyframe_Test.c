#include "unity.h"
#include "JSON_test_helpers.h"
#include "WithBones_Sprite_Animation_Keyframe.h"

typedef WithBones_Sprite_Animation_Keyframe Keyframe;
static Keyframe *key;

void setUp(void)
{
    key = WithBones_Sprite_Animation_Keyframe_alloc();
    TEST_ASSERT_NOT_NULL(key);
}

void tearDown(void)
{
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

static void test_round_trip_preserves_all_fields(void)
{
    *key = (Keyframe){.x = 1, .y = 2, .z = -3, .time = 1.75f,
                      .active = 1, .easeIn = 1, .easeOut = 0,
                      .type = WithBones_Animation_Keyframe_Type_Scale};
    Keyframe copy = {0};
    ROUND_TRIP(WithBones_Sprite_Animation_Keyframe, key, &copy);
    TEST_ASSERT_EQUAL_FLOAT(key->x, copy.x);
    TEST_ASSERT_EQUAL_FLOAT(key->y, copy.y);
    TEST_ASSERT_EQUAL_FLOAT(key->z, copy.z);
    TEST_ASSERT_EQUAL_FLOAT(key->time, copy.time);
    TEST_ASSERT_EQUAL_INT(key->active, copy.active);
    TEST_ASSERT_EQUAL_INT(key->type, copy.type);
    TEST_ASSERT_EQUAL_INT(key->easeIn, copy.easeIn);
    TEST_ASSERT_EQUAL_INT(key->easeOut, copy.easeOut);
}

// Grow the document one value at a time so every field in turn runs out of room.
static void test_write_fails_until_the_document_has_room(void)
{
    const int needed = 1 + 2 * 8; // the object, then a key and value per field
    for (int values = 1; values <= needed; values++) {
        char memory[1024];
        yyjson_alc pool;
        TEST_ASSERT_TRUE(yyjson_alc_pool_init(&pool, memory, sizeof(memory)));
        yyjson_mut_doc *doc = yyjson_mut_doc_new(&pool);
        TEST_ASSERT_TRUE(yyjson_mut_doc_set_val_pool_size(doc, values));
        yyjson_mut_val *object = yyjson_mut_obj(doc);
        TEST_ASSERT_NOT_NULL(object);
        // Use up the rest of the memory so the document cannot grow again.
        for (size_t size = sizeof(memory); size; size /= 2)
            while (pool.malloc(pool.ctx, size)) {}
        TEST_ASSERT_EQUAL(values == needed,
                          WithBones_Sprite_Animation_Keyframe_toJSON(key, doc, object));
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_reset_restores_active_key_with_no_easing);
    RUN_TEST(test_round_trip_preserves_all_fields);
    RUN_TEST(test_write_fails_until_the_document_has_room);
    return UNITY_END();
}
