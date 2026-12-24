#ifndef JSON_TEST_HELPERS_H
#define JSON_TEST_HELPERS_H

#include "unity.h"
#include "json.h"
#include <stdlib.h>

// Write an object to text and parse it back for a complete round trip.
#define ROUND_TRIP(name, source, target)                                                                     \
  do                                                                                                         \
  {                                                                                                          \
    yyjson_mut_doc* written = yyjson_mut_doc_new(NULL);                                                      \
    yyjson_mut_val* object = yyjson_mut_obj(written);                                                        \
    yyjson_mut_doc_set_root(written, object);                                                                \
    TEST_ASSERT_TRUE(name##_to_json(source, written, object));                                               \
    size_t length;                                                                                           \
    char* text = yyjson_mut_write(written, 0, &length);                                                      \
    TEST_ASSERT_NOT_NULL(text);                                                                              \
    yyjson_doc* parsed = yyjson_read(text, length, 0);                                                       \
    TEST_ASSERT_NOT_NULL(parsed);                                                                            \
    TEST_ASSERT_EQUAL_PTR(target, name##_from_json(target, yyjson_doc_get_root(parsed)));                    \
    yyjson_doc_free(parsed);                                                                                 \
    free(text);                                                                                              \
    yyjson_mut_doc_free(written);                                                                            \
  } while (0)

#endif
