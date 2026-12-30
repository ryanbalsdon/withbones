// How the interface is made of sprites
//
// A plate is a rectangle that can be any size, and it is the best use of bones here. It has
// a bone in each corner, and each holds a piece of the art that never changes shape. The
// edges and the middle between them have corners that follow those bones, so they stretch.
//
// Its size is an animation. In "width", the bones on the right move one point further out
// for each second. Selecting it with an offset of 200 seconds makes the plate 200 points
// wide. Hovering and pressing are animations too, and all of them play together.
//
// Icons, knobs and switches are simpler sprites with the same "hover" and "press".

#include "skin.h"
#include <math.h>
#include <stdio.h>
#include <withbones/edit.h>
#include "rect.h"
#include "theme.h"

// Where a piece of art is, in pixels of the sheet. Its top left is the origin.
typedef struct {
  float x, y, size;
} art_t;

static const float longest = 4096;    // how far a plate can stretch, in points
static const float plate_corner = 24; // in pixels of the sheet

static wb_sprite_t* plates[PLATE_COUNT];
static wb_sprite_t* icons[ICON_COUNT];
static wb_sprite_t *knob, *slider;

static wb_sprite_t* make_plate(art_t art);
static wb_sprite_t* make_icon(art_t art, float scale);
static wb_sprite_t* make_slider(art_t art);
static void add_piece(wb_sprite_t* sprite, const char* name, wb_rect_t pixels, wb_point_t origin,
                      float scale);
static void add_key(wb_sprite_t* sprite, const char* animation, const char* layer, int type, float time,
                    float x, float y, float z);
static void add_scaling(wb_sprite_t* sprite, const char* animation, const char* layer, float scale);
static float units(float pixels);
static void pose(wb_sprite_t* sprite, float hover, float press);

bool skin_load(void)
{
  for (int i = 0; i < PLATE_COUNT; i++)
  {
    plates[i] = make_plate((art_t){i * 64, 0, 64});
    if (plates[i] == NULL) return false;
  }
  for (int i = 0; i < ICON_COUNT; i++)
  {
    icons[i] = make_icon((art_t){i % 10 * 48, 64 + i / 10 * 48, 48}, 1);
    if (icons[i] == NULL) return false;
  }
  knob = make_icon((art_t){384, 0, 64}, 1);
  slider = make_slider((art_t){384, 0, 64});
  return knob != NULL && slider != NULL;
}

// ---- Draw ----

void skin_plate(plate_t plate, wb_rect_t rect, wb_colour_t colour, float hover, float press)
{
  wb_sprite_t* sprite = plates[plate];
  // Shrink the corners of a small plate, or they would overlap and show through each other.
  float room = fminf(rect.size.width, rect.size.height) / (2 * units(plate_corner) * SHEET_POINTS);
  float shrink = fminf(fmaxf(room, 0.01f), 1);
  wb_sprite_set_scale(sprite, SHEET_POINTS * shrink);
  pose(sprite, hover, press);
  wb_sprite_add_animation_selection(sprite, "width", fminf(rect.size.width / shrink, longest));
  wb_sprite_add_animation_selection(sprite, "height", fminf(rect.size.height / shrink, longest));
  draw_sprite(sprite, rect.origin, colour);
}

void skin_icon(icon_t icon, wb_point_t centre, float size, wb_colour_t colour, float hover, float press)
{
  wb_sprite_set_scale(icons[icon], SHEET_POINTS * size / 24);
  pose(icons[icon], hover, press);
  draw_sprite(icons[icon], centre, colour);
}

void skin_turned_icon(icon_t icon, wb_point_t centre, float size, wb_colour_t colour, float angle)
{
  wb_sprite_set_scale(icons[icon], SHEET_POINTS * size / 24);
  pose(icons[icon], 0, 0);
  angle = fmodf(angle, 360);
  wb_sprite_add_animation_selection(icons[icon], "turn", angle < 0 ? angle + 360 : angle);
  draw_sprite(icons[icon], centre, colour);
}

void skin_knob(wb_point_t centre, wb_colour_t colour, float hover, float press)
{
  pose(knob, hover, press);
  draw_sprite(knob, centre, colour);
}

void skin_switch(wb_point_t lower_left, wb_colour_t off, wb_colour_t on, float amount, float hover)
{
  // The art of the pill is smaller than its square, so it reaches past the edges here.
  skin_plate(PLATE_PILL, wb_rect(lower_left.x - 1, lower_left.y - 7, SWITCH_WIDTH + 2, 32),
             mixed(off, on, amount), 0, 0);
  pose(slider, hover, 0);
  wb_sprite_add_animation_selection(slider, "on", amount);
  draw_sprite(slider, wb_point(lower_left.x + SWITCH_HEIGHT / 2.0f, lower_left.y + SWITCH_HEIGHT / 2.0f),
              COLOUR_TEXT);
}

// The caller can then play more on top.
static void pose(wb_sprite_t* sprite, float hover, float press)
{
  wb_sprite_reset_animation_selection(sprite, NULL);
  wb_sprite_add_animation_selection(sprite, "hover", hover);
  wb_sprite_add_animation_selection(sprite, "press", press);
}

// ---- Make a plate ----

// The lower left of the art is the sprite's origin.
static wb_sprite_t* make_plate(art_t art)
{
  wb_sprite_t* sprite = wb_sprite_alloc();
  if (sprite == NULL) return NULL;
  wb_sprite_set_scale(sprite, SHEET_POINTS);
  const float corner = plate_corner, far = art.size - corner;
  const wb_point_t origin = wb_point(art.x, art.y + art.size);

  // Four corners, which are the bones.
  static const char* const names[4] = {"lower left", "lower right", "upper left", "upper right"};
  for (int i = 0; i < 4; i++)
  {
    float x = i % 2 ? far : 0, y = i / 2 ? 0 : far;
    add_piece(sprite, names[i], wb_rect(art.x + x, art.y + y, corner, corner), origin, 1);
    float outwards_x = i % 2 ? 1 : -1, outwards_y = i / 2 ? 1 : -1;
    // An offset of nothing would leave no plate at all, so start from the art's own size.
    if (i % 2)
    {
      add_key(sprite, "width", names[i], WB_KEYFRAME_TYPE_TRANSLATION, 0, -units(art.size), 0, 0);
      add_key(sprite, "width", names[i], WB_KEYFRAME_TYPE_TRANSLATION, longest, units(2 * longest - art.size),
              0, 0);
    }
    if (i / 2)
    {
      add_key(sprite, "height", names[i], WB_KEYFRAME_TYPE_TRANSLATION, 0, 0, -units(art.size), 0);
      add_key(sprite, "height", names[i], WB_KEYFRAME_TYPE_TRANSLATION, longest, 0,
              units(2 * longest - art.size), 0);
    }
    add_key(sprite, "hover", names[i], WB_KEYFRAME_TYPE_TRANSLATION, 0, 0, 0, 0);
    add_key(sprite, "hover", names[i], WB_KEYFRAME_TYPE_TRANSLATION, 1, units(outwards_x), units(outwards_y),
            0);
    add_key(sprite, "press", names[i], WB_KEYFRAME_TYPE_TRANSLATION, 0, 0, 0, 0);
    add_key(sprite, "press", names[i], WB_KEYFRAME_TYPE_TRANSLATION, 1, -units(3 * outwards_x),
            -units(3 * outwards_y), 0);
  }

  // Five pieces that stretch between them. Each corner follows whichever bone it touches.
  static const struct {
    const char* name;
    int column, row; // of three, from the lower left
  } between[5] = {{"bottom", 1, 0}, {"left", 0, 1}, {"middle", 1, 1}, {"right", 2, 1}, {"top", 1, 2}};
  const float starts[4] = {0, corner, far, art.size};
  for (int i = 0; i < 5; i++)
  {
    int column = between[i].column, row = between[i].row;
    float left = starts[column], right = starts[column + 1];
    float top = starts[2 - row], bottom = starts[3 - row];
    add_piece(sprite, between[i].name, wb_rect(art.x + left, art.y + top, right - left, bottom - top), origin,
              1);
    for (int j = 0; j < 4; j++)
    {
      int bone_column = column == 1 ? j % 2 : column / 2, bone_row = row == 1 ? j / 2 : row / 2;
      wb_sprite_follow(sprite, between[i].name, j, names[bone_row * 2 + bone_column], false);
    }
  }
  return sprite;
}

// ---- Make the others ----

// The middle of the art is the sprite's origin.
static wb_sprite_t* make_icon(art_t art, float scale)
{
  wb_sprite_t* sprite = wb_sprite_alloc();
  if (sprite == NULL) return NULL;
  wb_sprite_set_scale(sprite, SHEET_POINTS);
  add_piece(sprite, "icon", wb_rect(art.x, art.y, art.size, art.size),
            wb_point(art.x + art.size / 2, art.y + art.size / 2), scale);
  add_scaling(sprite, "hover", "icon", 1.15f);
  add_scaling(sprite, "press", "icon", 0.82f);
  add_key(sprite, "turn", "icon", WB_KEYFRAME_TYPE_ROTATION, 0, 0, 0, 0);
  add_key(sprite, "turn", "icon", WB_KEYFRAME_TYPE_ROTATION, 360, 0, 0, 360);
  return sprite;
}

// A knob that slides to the right.
static wb_sprite_t* make_slider(art_t art)
{
  // It is a little smaller than a handle, so that it fits inside its track.
  wb_sprite_t* sprite = make_icon(art, 0.62f);
  if (sprite == NULL) return NULL;
  const float distance = 2 * (SWITCH_WIDTH - SWITCH_HEIGHT);
  wb_sprite_set_scale(sprite, SHEET_POINTS);
  add_key(sprite, "on", "icon", WB_KEYFRAME_TYPE_TRANSLATION, 0, 0, 0, 0);
  add_key(sprite, "on", "icon", WB_KEYFRAME_TYPE_TRANSLATION, 1, units(distance), 0, 0);
  return sprite;
}

// ---- Helpers ----

// The rectangle is in pixels, from the top left of the sheet to the piece's own top left. The
// origin is where the sprite starts from there, so that its shape is around zero.
static void add_piece(wb_sprite_t* sprite, const char* name, wb_rect_t pixels, wb_point_t origin, float scale)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, name, NULL);
  for (int i = 0; i < 4; i++)
  {
    float x = pixels.origin.x + (i % 2 ? pixels.size.width : 0);
    float y = pixels.origin.y + (i / 2 ? 0 : pixels.size.height);
    wb_layer_set_vertex(layer, i, units(x - origin.x) * scale, units(origin.y - y) * scale);
    wb_layer_set_uv(layer, i, units(x), 1 - units(y));
  }
}

static void add_key(wb_sprite_t* sprite, const char* animation, const char* layer, int type, float time,
                    float x, float y, float z)
{
  if (!wb_sprite_has_animation(sprite, animation, wb_sprite_find_layer(sprite, layer)))
    wb_sprite_add_animation(sprite, animation, layer);
  wb_sprite_set_animation_length(sprite, animation, longest);
  // Linear, so that a time in the animation is a size.
  const wb_keyframe_t key = {.type = type, .time = time, .x = x, .y = y, .z = z, .easing = WB_EASING_LINEAR};
  wb_sprite_add_keyframe(sprite, animation, layer, key);
}

static void add_scaling(wb_sprite_t* sprite, const char* animation, const char* layer, float scale)
{
  add_key(sprite, animation, layer, WB_KEYFRAME_TYPE_SCALE, 0, 1, 1, 1);
  add_key(sprite, animation, layer, WB_KEYFRAME_TYPE_SCALE, 1, scale, scale, 1);
}

// The sheet is 1 high and 1 wide.
static float units(float pixels)
{
  return pixels / SHEET_SIZE;
}
