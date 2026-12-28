// The screen that both viewers show. interface.h explains how a viewer uses it.
//
// Every frame, advance_interface moves time on and build_pictures turns everything
// into meshes: the scene, the buttons, the timeline and the text. The dinosaur, the
// clock and their effects are in scene.c.

#include "interface.h"
#include "shapes.h"
#include "text.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int clip;
static float clip_time, duration; // the clock has no duration, because it never ends
static bool playing;
static const char* renderer_name;
static wb_mesh_t *backdrop, *panels, *title, *labels;
static wb_colour_t page, light, red;

// The first ones choose a clip.
enum { BUTTON_EXPLODE = CLIP_COUNT, BUTTON_RAIN, BUTTON_PLAY, BUTTON_COUNT };

// What the pointer is over and what it is holding down: a button, or one of these.
enum { NOTHING = -1, TIMELINE = BUTTON_COUNT };
static int hovered = NOTHING, held = NOTHING;

// The scene is always SCENE_WIDTH units wide. Controls keep the same size in points,
// so on a small screen they cover more units and wrap onto more rows.
static const float margin = 16, header_height = 48, gap = 12, row_gap = 8;
static const float button_height = 40, timeline_height = 28, title_points = 34, label_points = 19;
static const float widest_scene = 1200;

static struct {
  float width, height, pixels_per_point;
  float unit; // scene units in one point
  wb_rect_t visible;
  wb_rect_t buttons[BUTTON_COUNT];
  wb_rect_t timeline; // the part that takes clicks
} layout;

static void build_backdrop(void);
static void build_surround(void);
static void build_header(void);
static void build_buttons(void);
static void build_timeline(void);
static void add_label(const char* text, float x, float middle, wb_colour_t colour);
static wb_rect_t stage(void);
static void set_unit(float scene_width);
static int place_buttons(void);
static void start_clip(int index);
static void pause_at(float new_time);
static const char* button_label(int button);
static unsigned button_fill(int button);
static bool is_button_on(int button);
static void push_button(int button);
static int control_at(wb_point_t point);
static bool contains(wb_rect_t rect, wb_point_t point);
static wb_point_t point_in_scene(float x, float y);

// ---- Start and stop ----

bool start_interface(const char* json, const void* ttf, const char* renderer)
{
  stop_interface();
  renderer_name = renderer;
  wb_mesh_t** const meshes[] = {&backdrop, &panels, &title, &labels};
  for (int i = 0; i < 4; ++i)
  {
    *meshes[i] = wb_mesh_alloc();
    if (*meshes[i] == NULL) return false;
  }
  if (!load_text(ttf)) return false;
  if (!load_scene(json)) return false;
  start_clip(0);
  resize_interface(1000, 860, 1);
  return true;
}

void stop_interface(void)
{
  wb_mesh_t** const meshes[] = {&backdrop, &panels, &title, &labels};
  for (int i = 0; i < 4; ++i)
    *meshes[i] = wb_mesh_free(*meshes[i]);
  free_scene();
  memset(&layout, 0, sizeof(layout));
  forget_pointer();
}

// ---- Every frame ----

void advance_interface(float delta)
{
  // Skip ahead no further than this if the window was hidden.
  delta = fminf(fmaxf(delta, 0), 0.1f);
  if (playing) clip_time = duration > 0 ? fmodf(clip_time + delta, duration) : clip_time + delta;
  advance_effects(clip_time, delta);
}

int build_pictures(picture_t pictures[MAX_PICTURES])
{
  page = colour_from(0x111516, 1);
  light = colour_from(0xF7F3EA, 1);
  red = colour_from(0xFF7561, 1);
  wb_mesh_t* const meshes[] = {backdrop, panels, title, labels};
  for (int i = 0; i < 4; ++i)
    wb_mesh_remove_vertices(meshes[i]);
  build_backdrop();
  build_surround();
  build_header();
  build_buttons();
  build_timeline();

  int count = 0;
  pictures[count++] = (picture_t){.mesh = backdrop};
  if (!is_exploding())
    pictures[count++] =
        (picture_t){subject_at(clip_time), subject_lower_left(), is_clock() ? IMAGE_CLOCK : IMAGE_SKIN};
  pictures[count++] = (picture_t){.mesh = wb_blaster_render_to_mesh(scene_debris()), .image = IMAGE_DOT};
  pictures[count++] = (picture_t){.mesh = wb_blaster_render_to_mesh(scene_rain()), .image = IMAGE_DOT};
  pictures[count++] = (picture_t){.mesh = panels};
  pictures[count++] = (picture_t){.mesh = title, .image = IMAGE_TITLE};
  pictures[count++] = (picture_t){.mesh = labels, .image = IMAGE_LABEL};
  return count;
}

wb_image_t image_pixels(image_name_t image)
{
  return image >= IMAGE_TITLE ? text_image(image - IMAGE_TITLE) : (wb_image_t){0};
}

int image_version(image_name_t image)
{
  return image >= IMAGE_TITLE ? text_version(image - IMAGE_TITLE) : 0;
}

// ---- Layout ----

void resize_interface(float width, float height, float pixels_per_point)
{
  if (width == layout.width && height == layout.height && pixels_per_point == layout.pixels_per_point) return;
  if (!(width > 0 && height > 0 && pixels_per_point > 0)) return;
  layout.width = width;
  layout.height = height;
  layout.pixels_per_point = pixels_per_point;

  // A narrower scene can need another row of buttons, so settle in a few steps.
  float scene_width = fmaxf(fminf(width - 2 * margin, widest_scene), 100), controls = 0, total = 0;
  for (int attempt = 0; attempt < 4; ++attempt)
  {
    set_unit(scene_width);
    controls = gap + place_buttons() * (button_height + row_gap) - row_gap + gap + timeline_height;
    total = header_height + scene_width * SCENE_HEIGHT / SCENE_WIDTH + controls;
    float spare = height - 2 * margin - total;
    if (spare >= -0.5f) break;
    scene_width = fmaxf(scene_width + spare * SCENE_WIDTH / SCENE_HEIGHT, 100);
  }

  const float u = layout.unit;
  layout.timeline =
      wb_rect(0, -controls * u, SCENE_WIDTH - text_width(TEXT_LABEL, "0.00 / 0.00 s ") - 2 * gap * u,
              timeline_height * u);
  layout.visible =
      wb_rect((SCENE_WIDTH - width * u) / 2, -controls * u - (height - total) / 2 * u, width * u, height * u);
}

wb_rect_t visible_rect(void)
{
  return layout.visible;
}

// ---- Input ----

void move_pointer(float x, float y)
{
  wb_point_t point = point_in_scene(x, y);
  hovered = control_at(point);
  if (held == TIMELINE) pause_at(point.x / layout.timeline.size.width * duration);
}

void press_pointer(float x, float y)
{
  held = control_at(point_in_scene(x, y));
  move_pointer(x, y);
}

void release_pointer(float x, float y)
{
  move_pointer(x, y);
  int released = held;
  held = NOTHING;
  if (released >= 0 && released < BUTTON_COUNT && released == hovered) push_button(released);
}

void forget_pointer(void)
{
  hovered = held = NOTHING;
}

bool is_pointer_on_control(void)
{
  return hovered != NOTHING || held == TIMELINE;
}

void press_key(char key)
{
  const float step = 1 / 60.0f;
  if (key >= '1' && key < '1' + CLIP_COUNT) push_button(key - '1');
  if (key == 'X') push_button(BUTTON_EXPLODE);
  if (key == 'R') push_button(BUTTON_RAIN);
  if (key == ' ') push_button(BUTTON_PLAY);
  if (key == '<') pause_at(clip_time - step);
  if (key == '>') pause_at(clip_time + step);
}

// ---- Helpers for drawing ----

static void build_backdrop(void)
{
  const wb_point_t centre = {SCENE_WIDTH / 2, SCENE_HEIGHT / 2};
  const wb_colour_t shadow = colour_from(0x000000, 0.267f);
  // Just large enough for the ellipse to reach the corners of the scene.
  add_ellipse(backdrop, centre, SCENE_WIDTH * 0.71f, SCENE_HEIGHT * 0.71f, colour_from(0x303B3F, 1),
              colour_from(0x1C2428, 1));
  if (shadow_radius() > 0)
    add_ellipse(backdrop, wb_point(SCENE_WIDTH / 2, SCENE_GROUND), shadow_radius(), 18, shadow, shadow);
}

// Covers whatever flew out of the scene.
static void build_surround(void)
{
  const float u = layout.unit, everywhere = layout.visible.size.width + layout.visible.size.height;
  add_frame(panels, stage(), 14 * u, everywhere, page);
  add_frame(panels, stage(), 14 * u, u, colour_from(0x374043, 1));
}

static void build_header(void)
{
  const float middle = SCENE_HEIGHT + header_height / 2 * layout.unit;
  wb_point_t pen = {0, middle - 0.3f * text_height(TEXT_TITLE)};
  pen.x += add_text(TEXT_TITLE, title, "With", pen, light);
  add_text(TEXT_TITLE, title, "Bones", pen, red);
  add_label(renderer_name, SCENE_WIDTH - text_width(TEXT_LABEL, renderer_name), middle,
            colour_from(0xAAB7B7, 1));
}

static void build_buttons(void)
{
  for (int i = 0; i < BUTTON_COUNT; ++i)
  {
    const wb_rect_t rect = layout.buttons[i];
    const bool on = is_button_on(i);
    const unsigned fill = button_fill(i);
    add_frame(panels, rect, 9 * layout.unit, layout.unit, colour_from(on ? fill : 0x374043, 1));
    add_rounded_rect(panels, rect, 9 * layout.unit, colour_from(fill, 1));
    const char* label = button_label(i);
    add_label(label, rect.origin.x + (rect.size.width - text_width(TEXT_LABEL, label)) / 2,
              rect.origin.y + rect.size.height / 2, on ? colour_from(0x251711, 1) : light);
  }
}

static void build_timeline(void)
{
  if (duration <= 0) return;
  const wb_rect_t area = layout.timeline;
  const float u = layout.unit, middle = area.origin.y + area.size.height / 2,
              now = area.size.width * clip_time / duration;
  add_rounded_rect(panels, wb_rect(0, middle - 3 * u, area.size.width, 6 * u), 3 * u,
                   colour_from(0x4A565A, 1));
  add_rounded_rect(panels, wb_rect(0, middle - 3 * u, fmaxf(now, 6 * u), 6 * u), 3 * u,
                   colour_from(0xFF826D, 1));
  const wb_colour_t knob = colour_from(held == TIMELINE || hovered == TIMELINE ? 0xFFA08F : 0xFF826D, 1);
  add_ellipse(panels, wb_point(now, middle), 8 * u, 8 * u, knob, knob);

  char text[32];
  snprintf(text, sizeof(text), "%.2f / %.2f s", clip_time, duration);
  add_label(text, SCENE_WIDTH - text_width(TEXT_LABEL, text), middle, colour_from(0xAAB7B7, 1));
}

static void add_label(const char* text, float x, float middle, wb_colour_t colour)
{
  // Letters without tails look centred when the baseline is this far below.
  add_text(TEXT_LABEL, labels, text, wb_point(x, middle - 0.3f * text_height(TEXT_LABEL)), colour);
}

// ---- Helpers for layout ----

static wb_rect_t stage(void)
{
  return wb_rect(0, 0, SCENE_WIDTH, SCENE_HEIGHT);
}

// Text is measured in units, so its size has to be set first.
static void set_unit(float scene_width)
{
  layout.unit = SCENE_WIDTH / scene_width;
  float pixels_per_unit = layout.pixels_per_point / layout.unit;
  set_text_size(TEXT_TITLE, title_points * layout.unit, pixels_per_unit);
  set_text_size(TEXT_LABEL, label_points * layout.unit, pixels_per_unit);
  set_text_size(TEXT_CLOCK, SCENE_CLOCK_HEIGHT, pixels_per_unit);
}

// Fills rows from the left, with the play button at the far right. Returns how many.
static int place_buttons(void)
{
  const float u = layout.unit, padding = (SCENE_WIDTH / u < 440 ? 10 : 16) * u;
  float x = 0;
  int rows = 1;
  for (int i = 0; i < BUTTON_COUNT; ++i)
  {
    // Wide enough for either label, so the button does not change size.
    float width = 2 * padding + text_width(TEXT_LABEL, i == BUTTON_PLAY ? "Pause" : button_label(i));
    if (x + width > SCENE_WIDTH && x > 0)
    {
      x = 0;
      ++rows;
    }
    float left = i == BUTTON_PLAY ? SCENE_WIDTH - width : x;
    float bottom = -gap * u - rows * button_height * u - (rows - 1) * row_gap * u;
    layout.buttons[i] = wb_rect(left, bottom, width, button_height * u);
    x += width + row_gap * u;
  }
  return rows;
}

// ---- Helpers for clips and buttons ----

static void start_clip(int index)
{
  clip = index;
  duration = select_clip(index);
  clip_time = 0;
  playing = true;
}

static void pause_at(float new_time)
{
  playing = false;
  clip_time = fmaxf(duration > 0 ? fminf(new_time, duration) : new_time, 0);
}

static const char* button_label(int button)
{
  static const char* const names[] = {"Walk", "Jump", "Run", "Clock", "Explode", "Rain"};
  if (button == BUTTON_PLAY) return playing ? "Pause" : "Play";
  return names[button];
}

static unsigned button_fill(int button)
{
  const bool pressed = held == button && hovered == button;
  if (is_button_on(button)) return pressed ? 0xD96A58 : 0xFF826D;
  if (pressed) return 0x55646A;
  if (hovered == button) return 0x404C50;
  return 0x273033;
}

static bool is_button_on(int button)
{
  return button == clip || (button == BUTTON_RAIN && is_raining());
}

static void push_button(int button)
{
  if (button < CLIP_COUNT) start_clip(button);
  if (button == BUTTON_EXPLODE) explode(clip_time);
  if (button == BUTTON_RAIN) toggle_rain();
  if (button == BUTTON_PLAY) playing = !playing;
}

// ---- Helpers for the pointer ----

static int control_at(wb_point_t point)
{
  for (int i = 0; i < BUTTON_COUNT; ++i)
    if (contains(layout.buttons[i], point)) return i;
  return duration > 0 && contains(layout.timeline, point) ? TIMELINE : NOTHING;
}

static bool contains(wb_rect_t rect, wb_point_t point)
{
  return point.x >= rect.origin.x && point.x < rect.origin.x + rect.size.width && point.y >= rect.origin.y &&
         point.y < rect.origin.y + rect.size.height;
}

static wb_point_t point_in_scene(float x, float y)
{
  return wb_point(layout.visible.origin.x + x * layout.unit,
                  layout.visible.origin.y + layout.visible.size.height - y * layout.unit);
}
