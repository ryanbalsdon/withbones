// How a picture is cut into pieces
//
// cut_run shows the whole picture with every layer's outline over it. Pressing a corner drags
// that corner, pressing inside a piece drags all of it, and a new piece is a box that is
// dragged out or a loose part that is clicked. All of this is about places in the picture.
// shape.c works out what they mean for the shape of the piece.
//
// A drag always starts the change again from how the sprite was, so nothing drifts.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "canvas.h"
#include "geometry.h"
#include "input.h"
#include "pieces.h"
#include "rect.h"
#include "shape.h"
#include "theme.h"

typedef enum { DRAG_NOTHING, DRAG_CORNER, DRAG_PIECE, DRAG_NEW } drag_t;

enum { MOST_JOINED = 64 };

static drag_t drag;
static int corner;           // being dragged
static wb_point_t press;     // where the drag started, in the picture
static wb_point_t before[4]; // the corners then
static struct {
  int layer, corner;
} joined[MOST_JOINED]; // other layers' corners at the same place, which move too
static int joined_count;
static bool is_adding, has_moved;
static bool is_for_bone; // the new piece is a picture for the selected bone
static wb_mesh_t* picture;

static void draw_checks(wb_rect_t area, wb_rect_t bounds);
static void draw_pieces(int hovered);
static void draw_handles(int hovered_corner);
static void show_loose_part(void);
static void start_drag(int over_corner, int over_piece);
static void continue_drag(void);
static void finish_drag(void);
static void find_joined(void);
static wb_point_t snapped(wb_point_t point);
static bool find_loose_part(wb_point_t point, wb_rect_t* bounds);
static wb_rect_t spread_out(wb_image_t image, bool* seen, int x, int y);
static bool is_solid(wb_image_t image, int pixel);
static int corner_at_mouse(void);
static int piece_at_mouse(void);

bool cut_run(wb_rect_t area, touch_t touch)
{
  wb_rect_t bounds = cut_bounds();
  wb_rect_t shown = wb_rect(canvas_to_screen(bounds.origin).x, canvas_to_screen(bounds.origin).y,
                            bounds.size.width * canvas_zoom(), bounds.size.height * canvas_zoom());
  draw_checks(area, shown);
  if (project_has_picture())
  {
    if (picture == NULL) picture = wb_mesh_alloc();
    wb_mesh_remove_vertices(picture);
    wb_mesh_add_rect(picture, bounds, (wb_colour_t){1, 1, 1, 1});
    draw_picture(picture, project.texture, canvas_origin(), canvas_zoom());
  }

  int over_corner = touch.over && !is_adding ? corner_at_mouse() : -1;
  int over_piece = touch.over && !is_adding && over_corner < 0 ? piece_at_mouse() : WB_NO_LAYER;
  if (touch.pressed) start_drag(over_corner, over_piece);
  if (touch.held && drag != DRAG_NOTHING) continue_drag();
  bool pans = drag == DRAG_NOTHING;

  draw_pieces(over_piece);
  draw_handles(drag == DRAG_CORNER ? corner : over_corner);
  if (drag == DRAG_NEW && has_moved)
  {
    wb_point_t end = snapped(canvas_mouse());
    wb_point_t box[4] = {press, {end.x, press.y}, {press.x, end.y}, end};
    canvas_draw_outline(box, 2, COLOUR_SELECTED);
    char size[48];
    snprintf(size, sizeof(size), "%.0f × %.0f", fabsf(end.x - press.x) * project_pixels(),
             fabsf(end.y - press.y) * project_pixels());
    canvas_show_note(size);
  }
  if (is_adding && touch.over && drag == DRAG_NOTHING) show_loose_part();

  if (touch.over && over_corner >= 0) ui_set_cursor(CURSOR_HAND);
  if (touch.over && is_adding) ui_set_cursor(CURSOR_CROSS);
  if (touch.released) finish_drag();
  return pans;
}

wb_rect_t cut_bounds(void)
{
  return wb_rect(0, 0, 1, project_picture_height());
}

// ---- Draw ----

static void draw_checks(wb_rect_t area, wb_rect_t bounds)
{
  const float size = 12;
  float left = fmaxf(area.origin.x, bounds.origin.x), right = fminf(right_of(area), right_of(bounds));
  float bottom = fmaxf(area.origin.y, bounds.origin.y), top = fminf(top_of(area), top_of(bounds));
  if (right <= left || top <= bottom) return;
  draw_rect(wb_rect(left, bottom, right - left, top - bottom), colour(0x39454F));
  int first_column = (left - bounds.origin.x) / size, first_row = (bottom - bounds.origin.y) / size;
  for (int row = first_row; bounds.origin.y + row * size < top; row++)
  {
    for (int column = first_column + (first_column + row) % 2; bounds.origin.x + column * size < right;
         column += 2)
    {
      float x = fmaxf(bounds.origin.x + column * size, left), y = fmaxf(bounds.origin.y + row * size, bottom);
      float x_end = fminf(bounds.origin.x + (column + 1) * size, right);
      float y_end = fminf(bounds.origin.y + (row + 1) * size, top);
      if (x_end > x && y_end > y) draw_rect(wb_rect(x, y, x_end - x, y_end - y), colour(0x323D46));
    }
  }
}

static void draw_pieces(int hovered)
{
  for (int i = 0; i < wb_sprite_layer_count(project.sprite); i++)
  {
    if (i == project.layer || project_is_bone(i)) continue;
    wb_point_t corners[4];
    shape_get_cut(i, corners);
    bool hidden = wb_layer_is_hidden(wb_sprite_layer_at(project.sprite, i));
    if (hidden && i != hovered) continue;
    canvas_draw_outline(corners, i == hovered ? 2.4f : 1.4f,
                        i == hovered ? COLOUR_CREAM : faded(COLOUR_CREAM, 0.6f));
  }
  if (hovered != WB_NO_LAYER && hovered != project.layer && drag == DRAG_NOTHING)
    canvas_show_note(project_layer_name(hovered));
}

static void draw_handles(int hovered_corner)
{
  if (project.layer == WB_NO_LAYER || project_is_bone(project.layer)) return;
  wb_point_t corners[4], screen[4], ring[4];
  shape_get_cut(project.layer, corners);
  for (int i = 0; i < 4; i++)
    screen[i] = canvas_to_screen(corners[i]);
  for (int i = 0; i < 4; i++)
    ring[i] = screen[around[i]];
  draw_quad(ring, faded(COLOUR_SELECTED, 0.12f));
  canvas_draw_outline(corners, 2, COLOUR_SELECTED);
  wb_point_t middle = middle_of_corners(screen);
  for (int i = 0; i < 4; i++)
  {
    wb_corner_t info = wb_layer_get_corner(wb_sprite_layer_at(project.sprite, project.layer), i);
    // A corner that follows another layer is a different colour.
    wb_colour_t colour_of_knob = info.follows == WB_NO_LAYER ? COLOUR_SELECTED : colour(0x7FD1FF);
    skin_knob(screen[i], colour_of_knob, i == hovered_corner, i == hovered_corner && drag == DRAG_CORNER);
    // Its number is just outside the piece.
    wb_point_t out = minus(screen[i], middle);
    float length = fmaxf(hypotf(out.x, out.y), 1);
    char number[4];
    snprintf(number, sizeof(number), "%d", i);
    wb_rect_t place =
        rect_around(wb_point(screen[i].x + out.x / length * 17, screen[i].y + out.y / length * 17), 16, 16);
    skin_plate(PLATE_FLAT, inside(place, -1), faded(COLOUR_EDGE, 0.8f), 0, 0);
    draw_text_in(FONT_SMALL, number, place, ALIGN_CENTRE, colour_of_knob);
  }
}

// Shows what a click would cut out.
static void show_loose_part(void)
{
  wb_rect_t part;
  if (!find_loose_part(canvas_mouse(), &part))
  {
    canvas_show_note("Drag a box around a part, or click a loose one");
    return;
  }
  wb_point_t low = part.origin, high = wb_point(right_of(part), top_of(part));
  wb_point_t box[4] = {low, {high.x, low.y}, {low.x, high.y}, high};
  canvas_draw_outline(box, 1.6f, COLOUR_SELECTED);
  canvas_show_note("Click to cut this out, or drag a box");
}

void cut_run_tools(wb_rect_t area)
{
  wb_rect_t bar = wb_rect(area.origin.x + 10, top_of(area) - 48, 154, 38);
  ui_touch("cut tools", bar);
  skin_plate(PLATE_FLAT, bar, faded(COLOUR_PANEL, 0.94f), 0, 0);
  if (!project_has_picture())
  {
    ui_button_off(inside(bar, 4), ICON_PLUS, "New piece");
    return;
  }
  if (ui_button(inside(bar, 4), is_adding ? ICON_CROSS : ICON_PLUS,
                is_adding ? "Stop##new piece" : "New piece", is_adding ? BUTTON_NORMAL : BUTTON_BRIGHT))
    cut_start_new_piece();
  ui_tip("Drag a box around a part, or click a loose one (N)");
}

void cut_start_new_piece(void)
{
  is_adding = !is_adding && project_has_picture();
  is_for_bone = false;
}

void cut_start_bone_picture(void)
{
  is_adding = is_for_bone = project_has_picture();
}

bool cut_is_adding(void)
{
  return is_adding;
}

void cut_cancel(void)
{
  drag = DRAG_NOTHING;
  is_adding = false;
}

// ---- Drag ----

static void start_drag(int over_corner, int over_piece)
{
  press = canvas_mouse();
  has_moved = false;
  drag = DRAG_NOTHING;
  if (is_adding)
  {
    drag = DRAG_NEW;
    press = snapped(press);
    return;
  }
  if (over_corner < 0 && over_piece == WB_NO_LAYER) return;
  if (over_corner < 0) project_select(over_piece);
  drag = over_corner >= 0 ? DRAG_CORNER : DRAG_PIECE;
  corner = over_corner;
  shape_get_cut(project.layer, before);
  joined_count = 0;
  if (drag == DRAG_CORNER) find_joined();
}

static void continue_drag(void)
{
  wb_point_t distance = minus(canvas_mouse(), press);
  if (hypotf(distance.x, distance.y) * canvas_zoom() > 3) has_moved = true;
  if (!has_moved || drag == DRAG_NEW) return;
  project_restart_change();

  if (drag == DRAG_CORNER)
  {
    wb_point_t to = snapped(plus(before[corner], distance));
    shape_move_cut_corner(project.layer, corner, to);
    for (int i = 0; i < joined_count && !input.alt; i++)
      shape_move_cut_corner(joined[i].layer, joined[i].corner, to);
    char note[96];
    wb_point_t pixels = project_place_to_pixels(to);
    snprintf(note, sizeof(note), "%.0f, %.0f%s", pixels.x, pixels.y,
             joined_count > 0 && !input.alt ? "   Joined corners move too. Hold Alt for only this one" : "");
    canvas_show_note(note);
    project_changed("Move a corner of %s", project_layer_name(project.layer));
    return;
  }

  // Snap to whole pixels, and stop at the edges of the picture.
  float pixels = project_pixels();
  distance = wb_point(roundf(distance.x * pixels) / pixels, roundf(distance.y * pixels) / pixels);
  if (input.shift && fabsf(distance.x) > fabsf(distance.y))
    distance.y = 0;
  else if (input.shift)
    distance.x = 0;
  for (int i = 0; i < 4; i++)
  {
    distance.x = fminf(fmaxf(distance.x, -before[i].x), 1 - before[i].x);
    distance.y = fminf(fmaxf(distance.y, -before[i].y), project_picture_height() - before[i].y);
  }
  shape_move_cut(project.layer, distance);
  project_changed("Move %s in the picture", project_layer_name(project.layer));
}

static void finish_drag(void)
{
  if (drag == DRAG_NEW)
  {
    wb_point_t end = snapped(canvas_mouse());
    wb_rect_t box =
        wb_rect(fminf(press.x, end.x), fminf(press.y, end.y), fabsf(end.x - press.x), fabsf(end.y - press.y));
    bool found = has_moved || find_loose_part(canvas_mouse(), &box);
    const float smallest = 2 / project_pixels();
    if (!found) project_say("There is nothing to cut out there. Click a part, or drag a box around one");
    if (found && box.size.width >= smallest && box.size.height >= smallest)
    {
      if (is_for_bone && project_is_bone(project.layer))
        pieces_give_picture(box);
      else
        pieces_add(box);
      is_adding = false;
      ui_focus("layer name");
    }
  }
  drag = DRAG_NOTHING;
}

void cut_nudge(float x, float y)
{
  if (project.layer == WB_NO_LAYER || project_is_bone(project.layer)) return;
  shape_move_cut(project.layer, wb_point(x / project_pixels(), y / project_pixels()));
  project_changed("Move %s in the picture", project_layer_name(project.layer));
}

static void find_joined(void)
{
  const float closest = 0.5f / project_pixels();
  for (int layer = 0; layer < wb_sprite_layer_count(project.sprite); layer++)
  {
    bool hidden = wb_layer_is_hidden(wb_sprite_layer_at(project.sprite, layer));
    if (layer == project.layer || hidden || project_is_bone(layer)) continue;
    wb_point_t corners[4];
    shape_get_cut(layer, corners);
    for (int i = 0; i < 4; i++)
    {
      if (distance_between(corners[i], before[corner]) > closest || joined_count == MOST_JOINED) continue;
      joined[joined_count].layer = layer;
      joined[joined_count].corner = i;
      joined_count++;
    }
  }
}

// To another piece's corner if one is near, and otherwise to a whole pixel. Never outside
// the picture.
static wb_point_t snapped(wb_point_t point)
{
  float best = 8 / canvas_zoom(), pixels = project_pixels();
  wb_point_t to = wb_point(roundf(point.x * pixels) / pixels, roundf(point.y * pixels) / pixels);
  for (int layer = 0; layer < wb_sprite_layer_count(project.sprite) && !input.alt; layer++)
  {
    if (layer == project.layer && drag != DRAG_NEW) continue;
    if (wb_layer_is_hidden(wb_sprite_layer_at(project.sprite, layer)) || project_is_bone(layer)) continue;
    wb_point_t corners[4];
    shape_get_cut(layer, corners);
    for (int i = 0; i < 4; i++)
    {
      bool moves_too = false;
      for (int j = 0; j < joined_count; j++)
        moves_too = moves_too || (joined[j].layer == layer && joined[j].corner == i);
      if (moves_too && drag == DRAG_CORNER) continue;
      float distance = distance_between(corners[i], point);
      if (distance >= best) continue;
      best = distance;
      to = corners[i];
    }
  }
  return wb_point(fminf(fmaxf(to.x, 0), 1), fminf(fmaxf(to.y, 0), project_picture_height()));
}

// Finds the box around everything that is joined to the pixel under a point, by spreading out
// from it until there are only clear pixels. Returns false if the point is on one.
static bool find_loose_part(wb_point_t point, wb_rect_t* bounds)
{
  // Remembers the last part, because the mouse asks again every frame.
  static bool* seen;
  static const unsigned char* seen_in;
  static wb_rect_t seen_bounds;
  wb_image_t image = wb_texture_get_image(project.texture);
  const float top = project_picture_height();
  int x = point.x * image.width, y = (top - point.y) * image.width;
  if (point.x < 0 || point.y > top || x >= image.width || y >= image.height) return false;
  if (!is_solid(image, y * image.width + x)) return false;
  if (seen_in != image.pixels || !seen[y * image.width + x])
  {
    free(seen);
    seen = calloc(image.width * image.height, sizeof(*seen));
    seen_in = seen != NULL ? image.pixels : NULL;
    if (seen == NULL) return false;
    seen_bounds = spread_out(image, seen, x, y);
  }
  *bounds = seen_bounds;
  return true;
}

static wb_rect_t spread_out(wb_image_t image, bool* seen, int x, int y)
{
  int* waiting = malloc(image.width * image.height * sizeof(*waiting));
  int count = 0, left = x, right = x, top = y, bottom = y;
  if (waiting != NULL) waiting[count++] = y * image.width + x;
  seen[y * image.width + x] = true;
  while (count > 0)
  {
    int next = waiting[--count];
    x = next % image.width;
    y = next / image.width;
    if (x < left) left = x;
    if (x > right) right = x;
    if (y < top) top = y;
    if (y > bottom) bottom = y;
    for (int i = 0; i < 9; i++)
    {
      int beside_x = x + i % 3 - 1, beside_y = y + i / 3 - 1;
      if (beside_x < 0 || beside_y < 0 || beside_x >= image.width || beside_y >= image.height) continue;
      int beside = beside_y * image.width + beside_x;
      if (seen[beside] || !is_solid(image, beside)) continue;
      seen[beside] = true;
      waiting[count++] = beside;
    }
  }
  free(waiting);

  // One more pixel all around keeps its edge smooth.
  if (left > 0) left--;
  if (top > 0) top--;
  if (right < image.width - 1) right++;
  if (bottom < image.height - 1) bottom++;
  float pixel = 1.0f / image.width;
  return wb_rect(left * pixel, (image.height - bottom - 1) * pixel, (right + 1 - left) * pixel,
                 (bottom + 1 - top) * pixel);
}

static bool is_solid(wb_image_t image, int pixel)
{
  return image.pixels[pixel * 4 + 3] > 12;
}

// ---- What is under the mouse ----

static int corner_at_mouse(void)
{
  if (project.layer == WB_NO_LAYER || project_is_bone(project.layer)) return -1;
  wb_point_t corners[4];
  shape_get_cut(project.layer, corners);
  int nearest = -1;
  float best = 11 * input.reach;
  for (int i = 0; i < 4; i++)
  {
    float distance = distance_between(canvas_to_screen(corners[i]), input.mouse);
    if (distance < best) nearest = i;
    if (distance < best) best = distance;
  }
  return nearest;
}

// The smallest one, because a large piece can surround others.
static int piece_at_mouse(void)
{
  int smallest = WB_NO_LAYER;
  float best = INFINITY;
  for (int i = 0; i < wb_sprite_layer_count(project.sprite); i++)
  {
    if (wb_layer_is_hidden(wb_sprite_layer_at(project.sprite, i)) && i != project.layer) continue;
    if (project_is_bone(i)) continue;
    wb_point_t corners[4];
    shape_get_cut(i, corners);
    if (!is_inside_corners(canvas_mouse(), corners)) continue;
    float area = distance_between(corners[0], corners[3]) * distance_between(corners[1], corners[2]);
    if (area < best) smallest = i;
    if (area < best) best = area;
  }
  return smallest;
}
