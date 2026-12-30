#ifndef EDITOR_ROOM_H
#define EDITOR_ROOM_H

// Arrays that grow.

#include <stddef.h>
#include <stdlib.h>

// Makes an array long enough for this many items, and returns where it is now. When it has to grow, it
// at least doubles, so that adding one item at a time is quick. Returns NULL if memory runs out, and then
// the old array is still there.
static inline void* with_room(void* items, int* room, int count, size_t item_size)
{
  if (count <= *room) return items;
  int larger = count > *room * 2 ? count : *room * 2;
  void* moved = realloc(items, larger * item_size);
  if (moved != NULL) *room = larger;
  return moved;
}

#endif
