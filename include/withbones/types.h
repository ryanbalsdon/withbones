// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See LICENSE.

#ifndef WB_TYPES_H
#define WB_TYPES_H

// Points, sizes, rectangles and colours, used by every other header.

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

// A place in an image. It goes from (0, 0) at the top left to (1, 1) at the bottom right.
typedef struct {
  float u, v;
} wb_uv_t;

// Each part goes from 0 to 1.
typedef struct {
  float red, green, blue, alpha;
} wb_colour_t;

static inline wb_point_t wb_point(float x, float y)
{
  return (wb_point_t){x, y};
}

static inline wb_size_t wb_size(float width, float height)
{
  return (wb_size_t){width, height};
}

static inline wb_rect_t wb_rect(float x, float y, float width, float height)
{
  return (wb_rect_t){{x, y}, {width, height}};
}

#endif
