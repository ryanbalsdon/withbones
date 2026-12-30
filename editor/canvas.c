// How the main surface works
//
// canvas_run looks after the view, and leaves the rest to cut_run or pose_run. There are two
// views, because the picture and the posed sprite are seldom the same size. A view is where
// the sprite's origin is on the screen, and how many points one of its units takes. When the sprite is moved
// to make room in its frame, the view for posing goes the other way, so that it stays where it is.

#include "canvas.h"
#include <math.h>
#include <stdio.h>
#include "frame.h"
#include "geometry.h"
#include "input.h"
#include "rect.h"
#include "theme.h"

typedef struct {
  wb_point_t origin; // from the lower left of the area
  float zoom;
  bool is_fitted; // shows everything, until someone pans or zooms
  bool needs_fitting;
} view_t;

static view_t views[2] = {{.needs_fitting = true}, {.needs_fitting = true}}; // for cutting and for posing
static wb_rect_t area;
static bool is_panning;
static wb_point_t press;
static char note[128];

static view_t* view(void);
static void fit(void);
static void zoom_by(float amount, wb_point_t around);
static wb_point_t shift(void);
static void draw_empty(void);
static void run_view_buttons(void);
static void draw_note(void);
static void draw_message(void);

void canvas_run(wb_rect_t rect)
{
  // Keep the middle of the view in the middle when a panel opens or the window changes.
  for (int i = 0; i < 2 && area.size.width > 0; i++)
  {
    views[i].origin.x += (rect.size.width - area.size.width) / 2;
    views[i].origin.y += (rect.size.height - area.size.height) / 2;
    bool has_changed = rect.size.width != area.size.width || rect.size.height != area.size.height;
    if (views[i].is_fitted && has_changed) views[i].needs_fitting = true;
  }
  area = rect;
  draw_rect(area, COLOUR_BACK);
  if (!project_has_picture() && wb_sprite_layer_count(project.sprite) == 0)
  {
    draw_empty();
    draw_message();
    return;
  }
  if (view()->needs_fitting) fit();

  wb_rect_t clip = draw_clip(area);
  touch_t touch = ui_touch("canvas", area);
  if (project.mode != MODE_CUT) cut_cancel();
  bool is_on_frame = false;
  if (project.mode != MODE_CUT && frame_exists())
  {
    is_on_frame = frame_run(touch, !pose_is_on_handle());
    frame_draw(area);
  }
  if (is_on_frame) touch = (touch_t){0};
  bool wants_pan = project.mode == MODE_CUT ? cut_run(area, touch) : pose_run(area, touch);

  if (touch.pressed) is_panning = wants_pan;
  if (touch.pressed) press = input.mouse;
  // Clicking on nothing lets go of the selection, but panning keeps it.
  if (touch.clicked && is_panning && distance_between(press, input.mouse) < 4) project_select(WB_NO_LAYER);
  if (!touch.held) is_panning = false;
  if (((touch.held && is_panning) || (touch.over && input.panning)) &&
      (input.moved.x != 0 || input.moved.y != 0))
  {
    view()->origin = plus(view()->origin, input.moved);
    view()->is_fitted = false;
  }
  if (ui_takes_scroll("canvas", area) && input.scrolled.y != 0)
    zoom_by(powf(1.12f, input.scrolled.y), input.mouse);

  if (project.mode == MODE_CUT) cut_run_tools(area);
  if (project.mode != MODE_CUT) pose_run_tools(area);
  if (project.mode != MODE_CUT && wb_sprite_layer_count(project.sprite) == 0)
    draw_text_in(FONT_BODY, "Cut some pieces from the picture first", area, ALIGN_CENTRE, COLOUR_QUIET);
  run_view_buttons();
  draw_note();
  draw_message();
  draw_restore_clip(clip);
}

void canvas_reset_views(void)
{
  views[0].needs_fitting = views[1].needs_fitting = true;
}

void canvas_pinch(wb_point_t at, wb_point_t moved, float zoom)
{
  view()->origin = plus(view()->origin, moved);
  zoom_by(zoom, at);
}

// ---- The view ----

static view_t* view(void)
{
  return &views[project.mode == MODE_CUT ? 0 : 1];
}

static void fit(void)
{
  wb_rect_t bounds = project.mode == MODE_CUT ? cut_bounds() : pose_bounds();
  if (project.mode != MODE_CUT && frame_exists()) bounds = rect_around_both(bounds, frame_bounds());
  float width = fmaxf(bounds.size.width, 0.01f), height = fmaxf(bounds.size.height, 0.01f);
  // Leave room for the tools and for handles around the edge.
  float zoom = fminf((area.size.width - (ui_is_compact() ? 110 : 150)) / width,
                     (area.size.height - (ui_is_compact() ? 40 : 110)) / height);
  view()->zoom = fmaxf(zoom, 10);
  wb_point_t middle = minus(centre_of(bounds), shift());
  view()->origin =
      wb_point(area.size.width / 2 - middle.x * view()->zoom, area.size.height / 2 - middle.y * view()->zoom);
  view()->is_fitted = true;
  view()->needs_fitting = false;
}

static void zoom_by(float amount, wb_point_t around)
{
  wb_point_t fixed = canvas_from_screen(around);
  view()->zoom = fminf(fmaxf(view()->zoom * amount, 20), 40000);
  view()->is_fitted = false;
  wb_point_t moved = canvas_to_screen(fixed);
  view()->origin = plus(view()->origin, minus(around, moved));
}

wb_point_t canvas_origin(void)
{
  const wb_point_t moved = shift();
  return wb_point(area.origin.x + view()->origin.x - moved.x * view()->zoom,
                  area.origin.y + view()->origin.y - moved.y * view()->zoom);
}

// How far the sprite has moved without seeming to. The picture never does.
static wb_point_t shift(void)
{
  return project.mode == MODE_CUT ? wb_point(0, 0) : project.shift;
}

float canvas_zoom(void)
{
  return view()->zoom;
}

wb_point_t canvas_to_screen(wb_point_t point)
{
  return wb_point(canvas_origin().x + point.x * view()->zoom, canvas_origin().y + point.y * view()->zoom);
}

wb_point_t canvas_from_screen(wb_point_t point)
{
  return wb_point((point.x - canvas_origin().x) / view()->zoom, (point.y - canvas_origin().y) / view()->zoom);
}

wb_point_t canvas_mouse(void)
{
  return canvas_from_screen(input.mouse);
}

static void run_view_buttons(void)
{
  wb_rect_t rect = wb_rect(right_of(area) - 118, area.origin.y + 10, 108, 30);
  ui_touch("view buttons", rect);
  skin_plate(PLATE_FLAT, rect, faded(COLOUR_PANEL, 0.94f), 0, 0);
  char percent[16];
  // Compared with the picture's own pixels.
  snprintf(percent, sizeof(percent), "%.0f%%", 100 * view()->zoom / project_pixels());
  wb_rect_t button = inside(cut_right(&rect, 32), 3);
  if (ui_icon_button(button, ICON_FIT, "Show everything (F)", false)) fit();
  if (!ui_is_busy() && !input.control && input_take_key(GLFW_KEY_F)) fit();
  draw_text_in(FONT_SMALL, percent, rect, ALIGN_CENTRE, COLOUR_QUIET);
}

// ---- Drawing ----

void canvas_draw_outline(const wb_point_t corners[4], float width, wb_colour_t colour)
{
  for (int i = 0; i < 4; i++)
    draw_line(canvas_to_screen(corners[around[i]]), canvas_to_screen(corners[around[(i + 1) % 4]]), width,
              colour);
}

void canvas_show_note(const char* text)
{
  snprintf(note, sizeof(note), "%s", text);
}

static void draw_note(void)
{
  if (note[0] == '\0') return;
  float width = text_width(FONT_SMALL, note) + 16;
  float x = fminf(input.mouse.x + 18, right_of(area) - width - 4);
  wb_rect_t rect = wb_rect(x, fmaxf(input.mouse.y - 34, area.origin.y + 4), width, 22);
  skin_plate(PLATE_FLAT, rect, faded(COLOUR_EDGE, 0.92f), 0, 0);
  draw_text_in(FONT_SMALL, note, rect, ALIGN_CENTRE, COLOUR_CREAM);
  note[0] = '\0';
}

static void draw_empty(void)
{
  wb_point_t middle = centre_of(area);
  skin_icon(ICON_PICTURE, wb_point(middle.x, middle.y + 26), 64, COLOUR_FAINT, 0, 0);
  draw_text_in(FONT_BODY, "Open a picture to cut into pieces, or a sprite to change",
               wb_rect(area.origin.x, middle.y - 40, area.size.width, 24), ALIGN_CENTRE, COLOUR_QUIET);
  if (ui_is_compact()) return; // there is seldom anywhere to drop them from
  draw_text_in(FONT_SMALL, "You can also drop files on this window",
               wb_rect(area.origin.x, middle.y - 62, area.size.width, 20), ALIGN_CENTRE, COLOUR_FAINT);
}

static void draw_message(void)
{
  float age;
  const char* text = project_message(&age);
  if (text == NULL) return;
  float shown = fminf(fminf(age * 8, (5 - age) * 3), 1);
  float width = fminf(text_width(FONT_BODY, text) + 30, area.size.width - 20);
  wb_rect_t rect = rect_around(wb_point(centre_of(area).x, area.origin.y + 38 + 10 * shown), width, 32);
  skin_plate(PLATE_FLAT, rect, faded(COLOUR_CREAM, shown), 0, 0);
  draw_text_in(FONT_BODY, text, inside(rect, 4), ALIGN_CENTRE, faded(colour(0x2A2118), shown));
}
