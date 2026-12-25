// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_TYPES_H
#define WB_TYPES_H

#include <stdbool.h>

typedef struct {
  float x, y;
} wb_point_t;

typedef struct {
  float width, height;
} wb_size_t;

typedef struct {
  wb_point_t origin; // the lower left corner
  wb_size_t size;
} wb_rect_t;

static inline wb_point_t wb_point(float x, float y) { return (wb_point_t){x, y}; }
static inline wb_size_t wb_size(float width, float height) { return (wb_size_t){width, height}; }
static inline wb_rect_t wb_rect(float x, float y, float width, float height)
{
  return (wb_rect_t){{x, y}, {width, height}};
}

#endif
