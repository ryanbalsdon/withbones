#ifndef WB_STORAGE_H
#define WB_STORAGE_H

// Arrays that grow, and names that fit inside a struct.

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <withbones/sprite.h>

// WB_DEFINE_ARRAY(numbers, int) makes an array type, numbers_t, and these:
//
//   int numbers_count(&array)
//   int numbers_get(&array, index)         a copy of one item, below the count
//   int* numbers_at(&array, index)         a pointer to it, for items too big to copy
//   bool numbers_reserve(&array, count)    makes room for this many, false if memory runs out
//   bool numbers_add(&array, number)       makes more room if it needs to, and so can fail too
//   bool numbers_insert(&array, index, number)  the same, but before the one at the index
//   void numbers_remove(&array, index)
//   void numbers_shrink_to(&array, count)  drops the items after this many
//   void numbers_free(&array)              leaves it empty and ready to use again
//
// An array starts empty if it is all zeros. Adding can move the items, so don't keep a
// pointer from numbers_at. If the items are pointers, numbers_free does not free what
// they point to.
#define WB_DEFINE_ARRAY(name, item_t)                                                                        \
  typedef struct {                                                                                           \
    item_t* items;                                                                                           \
    int count, capacity;                                                                                     \
  } name##_t;                                                                                                \
                                                                                                             \
  static inline int name##_count(const name##_t* array)                                                      \
  {                                                                                                          \
    return array->count;                                                                                     \
  }                                                                                                          \
                                                                                                             \
  static inline item_t name##_get(const name##_t* array, int index)                                          \
  {                                                                                                          \
    return array->items[index];                                                                              \
  }                                                                                                          \
                                                                                                             \
  static inline item_t* name##_at(const name##_t* array, int index)                                          \
  {                                                                                                          \
    return &array->items[index];                                                                             \
  }                                                                                                          \
                                                                                                             \
  static inline void name##_shrink_to(name##_t* array, int count)                                            \
  {                                                                                                          \
    array->count = count;                                                                                    \
  }                                                                                                          \
                                                                                                             \
  static inline bool name##_reserve(name##_t* array, int capacity)                                           \
  {                                                                                                          \
    if (capacity <= array->capacity) return true;                                                            \
    if ((size_t)capacity > SIZE_MAX / sizeof(item_t)) return false;                                          \
    item_t* items = realloc(array->items, capacity * sizeof(item_t));                                        \
    if (items == NULL) return false;                                                                         \
    array->items = items;                                                                                    \
    array->capacity = capacity;                                                                              \
    return true;                                                                                             \
  }                                                                                                          \
                                                                                                             \
  static inline bool name##_add(name##_t* array, item_t item)                                                \
  {                                                                                                          \
    if (array->count == array->capacity)                                                                     \
    {                                                                                                        \
      if (array->capacity > INT_MAX / 2) return false;                                                       \
      if (!name##_reserve(array, array->capacity > 0 ? array->capacity * 2 : 4)) return false;               \
    }                                                                                                        \
    array->items[array->count++] = item;                                                                     \
    return true;                                                                                             \
  }                                                                                                          \
                                                                                                             \
  static inline bool name##_insert(name##_t* array, int index, item_t item)                                  \
  {                                                                                                          \
    if (!name##_add(array, item)) return false;                                                              \
    memmove(&array->items[index + 1], &array->items[index], (array->count - 1 - index) * sizeof(item_t));    \
    array->items[index] = item;                                                                              \
    return true;                                                                                             \
  }                                                                                                          \
                                                                                                             \
  static inline void name##_remove(name##_t* array, int index)                                               \
  {                                                                                                          \
    array->count--;                                                                                          \
    memmove(&array->items[index], &array->items[index + 1], (array->count - index) * sizeof(item_t));        \
  }                                                                                                          \
                                                                                                             \
  static inline void name##_free(name##_t* array)                                                            \
  {                                                                                                          \
    free(array->items);                                                                                      \
    *array = (name##_t){0};                                                                                  \
  }

// Returns false and changes nothing if the name is missing or too long. It may be part
// of the current name.
static inline bool wb_copy_name(char target[WB_NAME_SIZE], const char* name)
{
  if (name == NULL) return false;
  size_t size = strlen(name) + 1;
  if (size > WB_NAME_SIZE) return false;
  memmove(target, name, size);
  return true;
}

#endif
