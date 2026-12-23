#ifndef WithBones_Storage_h
#define WithBones_Storage_h

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Zero initialization gives an empty array. Store pointers for objects handed
// out to callers so growing the array never moves those objects.
#define WB_DEFINE_ARRAY(Name, Item)                                           \
    typedef struct { Item *items; int count, capacity; } Name;                \
    static inline int Name##_reserveOne(Name *array) {                        \
        if (array->count < array->capacity) return 1;                         \
        if (array->capacity > INT_MAX / 2) return 0;                         \
        int capacity = array->capacity ? array->capacity * 2 : 4;             \
        if ((size_t)capacity > SIZE_MAX / sizeof(Item)) return 0;            \
        Item *items = realloc(array->items, capacity * sizeof(Item));         \
        if (!items) return 0;                                                \
        array->items = items;                                                \
        array->capacity = capacity;                                          \
        return 1;                                                            \
    }

// Copy first because the supplied text may point into the current string.
static inline int wb_setString(char **target, const char *text) {
    if (!text) return 0;
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if (!copy) return 0;
    memcpy(copy, text, size);
    free(*target);
    *target = copy;
    return 1;
}

#endif
