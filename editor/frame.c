// See frame.h.
//
// frame_run turns the mouse's movement into whole pixels, and frame_grow does the rest. A drag always
// starts again from how the sprite was before it, so nothing drifts.

#include "frame.h"
#include <math.h>
#include <stdio.h>
#include "canvas.h"
#include "geometry.h"
#include "input.h"
#include "layout.h"
#include "rect.h"
#include "theme.h"

// Which edges the mouse is on. A corner has two of them.
typedef struct {
  bool left, top, right, bottom;
} edges_t;

static struct {
  bool is_on;
  edges_t edges;
  wb_point_t press; // on the screen
} drag;
static edges_t lit; // the edges to draw brighter

static void continue_drag(void);
static edges_t edges_at_mouse(void);
static bool has_any(edges_t edges);
static wb_rect_t frame_on_screen(void);

bool frame_run(touch_t touch, bool is_in_front)
{
  edges_t hovered = {0};
  if (touch.over && (!touch.held || touch.pressed) && is_in_front) hovered = edges_at_mouse();
  if (touch.pressed)
  {
    drag.is_on = has_any(hovered);
    drag.edges = hovered;
    drag.press = input.mouse;
    if (drag.is_on) project.is_playing = false;
  }
  const bool is_dragging = drag.is_on;
  if (is_dragging && touch.held) continue_drag();
  if (!touch.held || touch.released) drag.is_on = false;

  lit = is_dragging ? drag.edges : hovered;
  if (!has_any(lit)) return false;
  const bool is_sideways = lit.left || lit.right, is_upright = lit.top || lit.bottom;
  ui_set_cursor(is_sideways && is_upright ? CURSOR_CROSS : is_sideways ? CURSOR_SIDEWAYS : CURSOR_UPRIGHT);
  return true;
}

static void continue_drag(void)
{
  const wb_point_t distance = minus(input.mouse, drag.press);
  const float points = canvas_zoom() / project_pixels(); // for each pixel
  const float right = roundf(distance.x / points), up = roundf(distance.y / points);
  project_restart_change();
  if (right != 0 || up != 0)
    frame_grow(drag.edges.left ? -right : 0, drag.edges.top ? up : 0, drag.edges.right ? right : 0,
               drag.edges.bottom ? -up : 0);
  const wb_size_t size = wb_sprite_get_frame_size(project.sprite);
  char note[48];
  snprintf(note, sizeof(note), "%.0f × %.0f", size.width, size.height);
  canvas_show_note(note);
}

// ---- Change it ----

void frame_grow(float left, float top, float right, float bottom)
{
  if (!frame_exists()) return;
  const wb_size_t old = wb_sprite_get_frame_size(project.sprite);
  // The edge that moves inward is the one that stops.
  const float most_across = fmaxf(old.width - 1, 0), most_down = fmaxf(old.height - 1, 0);
  if (left + right < -most_across && left < 0) left = -most_across - right;
  if (left + right < -most_across) right = -most_across - left;
  if (top + bottom < -most_down && top < 0) top = -most_down - bottom;
  if (top + bottom < -most_down) bottom = -most_down - top;
  const wb_size_t size = {old.width + left + right, old.height + top + bottom};
  if (!wb_sprite_set_frame_size(project.sprite, size)) return;
  if (left != 0 || top != 0) project_shift(project_distance_from_pixels(wb_point(left, top)));
  project_changed("Resize the frame");
}

void frame_add(void)
{
  const wb_mesh_t* mesh = layout_mesh();
  if (frame_exists() || wb_mesh_vertex_count(mesh) == 0) return;
  const wb_rect_t bounds = wb_mesh_bounds(mesh);
  const wb_size_t image = wb_sprite_get_image_size(project.sprite);
  // In pixels, right and down from the upper left of the picture.
  const float left = floorf(bounds.origin.x * image.width);
  const float top = floorf(image.height - top_of(bounds) * image.width);
  const float right = ceilf(right_of(bounds) * image.width);
  const float bottom = ceilf(image.height - bounds.origin.y * image.width);
  if (!wb_sprite_set_frame_size(project.sprite, wb_size(right - left, bottom - top))) return;
  project_shift(project_distance_from_pixels(wb_point(-left, -top)));
  project_changed("Add a frame");
}

void frame_remove(void)
{
  if (!frame_exists()) return;
  wb_sprite_set_frame_size(project.sprite, wb_size(0, 0));
  project_changed("Remove the frame");
}

// ---- Draw ----

void frame_draw(wb_rect_t area)
{
  // The line is just outside, so that nothing inside is covered.
  const wb_rect_t frame = frame_on_screen(), line = inside(frame, -1);
  draw_rect(area, COLOUR_OUTSIDE);
  draw_rect(line, COLOUR_FAINT);
  wb_rect_t rest = line;
  if (lit.left) draw_rect(cut_left(&rest, 1), COLOUR_CREAM);
  rest = line;
  if (lit.right) draw_rect(cut_right(&rest, 1), COLOUR_CREAM);
  rest = line;
  if (lit.top) draw_rect(cut_top(&rest, 1), COLOUR_CREAM);
  rest = line;
  if (lit.bottom) draw_rect(cut_bottom(&rest, 1), COLOUR_CREAM);
  draw_rect(frame, COLOUR_BACK);
}

// ---- Where it is ----

bool frame_exists(void)
{
  return wb_sprite_get_frame_size(project.sprite).width > 0;
}

wb_rect_t frame_bounds(void)
{
  const wb_size_t frame = wb_sprite_get_frame_size(project.sprite);
  const wb_size_t image = wb_sprite_get_image_size(project.sprite);
  return wb_rect(0, (image.height - frame.height) / image.width, frame.width / image.width,
                 frame.height / image.width);
}

static wb_rect_t frame_on_screen(void)
{
  const wb_rect_t bounds = frame_bounds();
  const wb_point_t lower_left = canvas_to_screen(bounds.origin);
  return wb_rect(lower_left.x, lower_left.y, bounds.size.width * canvas_zoom(),
                 bounds.size.height * canvas_zoom());
}

static edges_t edges_at_mouse(void)
{
  edges_t edges = {0};
  const float reach = 5 * input.reach;
  const wb_rect_t frame = frame_on_screen();
  if (!frame_exists() || !rect_contains(inside(frame, -reach), input.mouse)) return edges;
  const float left = fabsf(input.mouse.x - frame.origin.x), right = fabsf(input.mouse.x - right_of(frame));
  const float bottom = fabsf(input.mouse.y - frame.origin.y), top = fabsf(input.mouse.y - top_of(frame));
  // Only the nearest, if it is too small to tell them apart.
  edges.left = left <= reach && left < right;
  edges.right = right <= reach && right <= left;
  edges.top = top <= reach && top < bottom;
  edges.bottom = bottom <= reach && bottom <= top;
  return edges;
}

static bool has_any(edges_t edges)
{
  return edges.left || edges.top || edges.right || edges.bottom;
}
