#ifndef WB_STORAGE_H
#define WB_STORAGE_H

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Zero initialization gives an empty array. Store pointers for objects handed
// out to callers so growing the array never moves those objects.
// WB_DEFINE_ARRAY(numbers, int) makes numbers_t and numbers_reserve_one.
#define WB_DEFINE_ARRAY(name, item_t)                                                                        \
  typedef struct {                                                                                           \
    item_t* items;                                                                                           \
    int count, capacity;                                                                                     \
  } name##_t;                                                                                                \
  static inline int name##_reserve_one(name##_t* array)                                                      \
  {                                                                                                          \
    if (array->count < array->capacity) return 1;                                                            \
    if (array->capacity > INT_MAX / 2) return 0;                                                             \
    int capacity = array->capacity ? array->capacity * 2 : 4;                                                \
    if ((size_t)capacity > SIZE_MAX / sizeof(item_t)) return 0;                                              \
    item_t* items = realloc(array->items, capacity * sizeof(item_t));                                        \
    if (!items) return 0;                                                                                    \
    array->items = items;                                                                                    \
    array->capacity = capacity;                                                                              \
    return 1;                                                                                                \
  }

// Copy first because the supplied text may point into the current string.
static inline int wb_set_string(char** target, const char* text)
{
  if (!text) return 0;
  size_t size = strlen(text) + 1;
  char* copy = malloc(size);
  if (!copy) return 0;
  memcpy(copy, text, size);
  free(*target);
  *target = copy;
  return 1;
}

#endif
