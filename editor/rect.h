#ifndef EDITOR_RECT_H
#define EDITOR_RECT_H

// Rectangles for laying out the window. It is measured in points, from the lower left.
//
// Everything is laid out by cutting pieces off a rectangle. cut_top(&area, 40), for
// example, returns the top 40 points of the area and leaves it that much shorter.

#include <stdbool.h>
#include <withbones/types.h>

static inline wb_rect_t cut_left(wb_rect_t* area, float width)
{
  wb_rect_t piece = {area->origin, {width, area->size.height}};
  area->origin.x += width;
  area->size.width -= width;
  return piece;
}

static inline wb_rect_t cut_right(wb_rect_t* area, float width)
{
  area->size.width -= width;
  return wb_rect(area->origin.x + area->size.width, area->origin.y, width, area->size.height);
}

static inline wb_rect_t cut_bottom(wb_rect_t* area, float height)
{
  wb_rect_t piece = {area->origin, {area->size.width, height}};
  area->origin.y += height;
  area->size.height -= height;
  return piece;
}

static inline wb_rect_t cut_top(wb_rect_t* area, float height)
{
  area->size.height -= height;
  return wb_rect(area->origin.x, area->origin.y + area->size.height, area->size.width, height);
}

// Smaller by this much on every side.
static inline wb_rect_t inside(wb_rect_t rect, float margin)
{
  return wb_rect(rect.origin.x + margin, rect.origin.y + margin, rect.size.width - 2 * margin,
                 rect.size.height - 2 * margin);
}

static inline wb_point_t centre_of(wb_rect_t rect)
{
  return wb_point(rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2);
}

static inline wb_rect_t rect_around(wb_point_t centre, float width, float height)
{
  return wb_rect(centre.x - width / 2, centre.y - height / 2, width, height);
}

static inline wb_rect_t rect_around_both(wb_rect_t a, wb_rect_t b)
{
  const float left = a.origin.x < b.origin.x ? a.origin.x : b.origin.x;
  const float bottom = a.origin.y < b.origin.y ? a.origin.y : b.origin.y;
  const float a_right = a.origin.x + a.size.width, b_right = b.origin.x + b.size.width;
  const float a_top = a.origin.y + a.size.height, b_top = b.origin.y + b.size.height;
  return wb_rect(left, bottom, (a_right > b_right ? a_right : b_right) - left,
                 (a_top > b_top ? a_top : b_top) - bottom);
}

static inline bool rect_contains(wb_rect_t rect, wb_point_t point)
{
  return point.x >= rect.origin.x && point.x < rect.origin.x + rect.size.width && point.y >= rect.origin.y &&
         point.y < rect.origin.y + rect.size.height;
}

static inline float right_of(wb_rect_t rect)
{
  return rect.origin.x + rect.size.width;
}

static inline float top_of(wb_rect_t rect)
{
  return rect.origin.y + rect.size.height;
}

#endif
