// How the interface is drawn
//
// draw_load copies the skin and the letters of three fonts into one image. After that, every
// function here adds triangles to one mesh, and draw_flush draws it. wb_font_add_text
// makes the letters, and wb_sprite_render_to_mesh the sprites. Both come through add_mesh,
// which moves and tints them.

#include "draw.h"
#include <GLFW/glfw3.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <withbones/font.h>
#include "files.h"
#include "rect.h"

typedef struct {
  wb_font_t* font;
  void *memory, *file;
  float height;      // in points
  float left, top;   // of its letters in the shared image, from 0 to 1
  float width, tall; // of its image compared with the shared one
} baked_font_t;

// How tall each font is, in points, from its highest letter to its lowest.
static const float heights[FONT_COUNT] = {14.5f, 17, 34};
static const char* const files[FONT_COUNT] = {"editor/assets/FiraSans-Medium.ttf",
                                              "editor/assets/FiraSans-Medium.ttf",
                                              "viewer/assets/TitanOne-Regular.ttf"};
// What can be written. Anything else is left out.
static const char letters[] =
    " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
    "abcdefghijklmnopqrstuvwxyz{|}~×°…–—•àáâäåæçèéêëìíîïñòóôöøùúûüÿßÀÁÂÄÅÆÇÈÉÊËÑÒÓÔÖØÙÚÛÜ";

static const char* const letters_of[FONT_COUNT] = {letters, letters, "WithBones"};

enum { SKIN_SIZE = 512 }; // the skin is above the letters

static wb_texture_t* sheet;
static wb_mesh_t *batch, *words;
static baked_font_t fonts[FONT_COUNT];
static float pixels_per_point;
static wb_rect_t clip;

static bool bake(font_t font, unsigned char* pixels, int* next_column);
static void add_mesh(const wb_mesh_t* mesh, wb_point_t at, wb_rect_t uvs, wb_colour_t tint);
static void add_quad(const wb_point_t corners[4], const wb_uv_t uvs[4], wb_colour_t colour);
static void apply_clip(void);
static float snapped(float points);

// The middle of the skin's flat plate is plain white, and its strip has soft edges.
static const wb_uv_t white = {96.0f / SHEET_SIZE, 32.0f / SHEET_SIZE};
static const float strip_left = 456.0f / SHEET_SIZE, strip_right = 500.0f / SHEET_SIZE;
static const float strip_top = 20.0f / SHEET_SIZE, strip_bottom = 44.0f / SHEET_SIZE;

// ---- Load ----

bool draw_load(float scale)
{
  wb_texture_t* skin = wb_texture_alloc();
  if (!wb_texture_load(skin, "editor/assets/skin.png")) return false;
  const wb_image_t art = wb_texture_get_image(skin);

  unsigned char* pixels = malloc(SHEET_SIZE * SHEET_SIZE * 4);
  if (pixels == NULL) return false;
  // White everywhere, so that clear pixels do not darken the edges.
  for (int i = 0; i < SHEET_SIZE * SHEET_SIZE * 4; i++)
    pixels[i] = i % 4 == 3 ? 0 : 255;
  for (int row = 0; row < art.height; row++)
    memcpy(pixels + row * SHEET_SIZE * 4, art.pixels + row * art.width * 4, art.width * 4);
  wb_texture_free(skin);

  pixels_per_point = scale;
  int next_column = 0;
  bool worked = true;
  for (int i = 0; i < FONT_COUNT; i++)
    worked = worked && bake(i, pixels, &next_column);

  if (sheet == NULL) sheet = wb_texture_alloc();
  if (batch == NULL) batch = wb_mesh_alloc();
  if (words == NULL) words = wb_mesh_alloc();
  worked = worked && wb_texture_load_image(sheet, (wb_image_t){pixels, SHEET_SIZE, SHEET_SIZE});
  free(pixels);
  return worked;
}

static bool bake(font_t font, unsigned char* pixels, int* next_column)
{
  const size_t memory_size = 8 << 20;
  baked_font_t* baked = &fonts[font];
  if (baked->file == NULL) baked->file = file_read(files[font]);
  if (baked->memory == NULL) baked->memory = malloc(memory_size);
  if (baked->file == NULL || baked->memory == NULL) return false;

  // Letters are sharpest when they are drawn at the size they were baked. Bake smaller ones
  // if a very fine screen would need more room than there is.
  wb_image_t image = {0};
  float scale = pixels_per_point;
  do
  {
    if (scale < 0.2f) return false;
    baked->font =
        wb_font_bake(baked->memory, memory_size, baked->file, heights[font] * scale, letters_of[font]);
    if (baked->font == NULL) return false;
    image = wb_font_get_image(baked->font);
    scale *= 0.8f;
  } while (*next_column + image.width > SHEET_SIZE || SKIN_SIZE + image.height > SHEET_SIZE);

  for (int row = 0; row < image.height; row++)
    memcpy(pixels + ((SKIN_SIZE + row) * SHEET_SIZE + *next_column) * 4, image.pixels + row * image.width * 4,
           image.width * 4);
  baked->height = heights[font];
  baked->left = (float)*next_column / SHEET_SIZE;
  baked->top = (float)SKIN_SIZE / SHEET_SIZE;
  baked->width = (float)image.width / SHEET_SIZE;
  baked->tall = (float)image.height / SHEET_SIZE;
  *next_column += image.width + 2;
  return true;
}

// ---- Every frame ----

void draw_start_frame(wb_size_t window, float scale)
{
  pixels_per_point = scale;
  clip = wb_rect(0, 0, window.width, window.height);
  glViewport(0, 0, window.width * scale, window.height * scale);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(0, window.width, 0, window.height, -1, 1);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glDisable(GL_SCISSOR_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_TEXTURE_2D);
  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glClear(GL_COLOR_BUFFER_BIT);
}

void draw_flush(void)
{
  if (wb_mesh_vertex_count(batch) > 0) wb_mesh_render_with_tex_id(batch, wb_texture_get_id(sheet));
  wb_mesh_remove_vertices(batch);
}

void draw_picture(wb_mesh_t* mesh, const wb_texture_t* texture, wb_point_t origin, float zoom)
{
  draw_flush();
  glPushMatrix();
  glTranslatef(origin.x, origin.y, 0);
  glScalef(zoom, zoom, 1);
  wb_mesh_render_with_tex_id(mesh, wb_texture_get_id(texture));
  glPopMatrix();
}

// ---- Shapes ----

void draw_rect(wb_rect_t rect, wb_colour_t colour)
{
  float left = rect.origin.x, bottom = rect.origin.y;
  draw_quad(
      (wb_point_t[4]){
          {left, bottom}, {right_of(rect), bottom}, {right_of(rect), top_of(rect)}, {left, top_of(rect)}},
      colour);
}

void draw_quad(const wb_point_t corners[4], wb_colour_t colour)
{
  add_quad(corners, (wb_uv_t[4]){white, white, white, white}, colour);
}

void draw_line(wb_point_t a, wb_point_t b, float width, wb_colour_t colour)
{
  float x = b.x - a.x, y = b.y - a.y, length = hypotf(x, y);
  if (length < 0.001f) return;
  // The strip fades out over its last sixth on each side, so make it that much wider.
  float across_x = -y / length * width * 0.6f, across_y = x / length * width * 0.6f;
  add_quad((wb_point_t[4]){{a.x - across_x, a.y - across_y},
                           {b.x - across_x, b.y - across_y},
                           {b.x + across_x, b.y + across_y},
                           {a.x + across_x, a.y + across_y}},
           (wb_uv_t[4]){{strip_left, strip_bottom},
                        {strip_right, strip_bottom},
                        {strip_right, strip_top},
                        {strip_left, strip_top}},
           colour);
}

void draw_dashed_line(wb_point_t a, wb_point_t b, float width, wb_colour_t colour)
{
  const float dash = 5;
  float length = hypotf(b.x - a.x, b.y - a.y);
  int count = length / dash;
  if (count > 400) count = 400;
  for (int i = 0; i < count; i += 2)
  {
    float from = i * dash / length, to = fminf((i + 1) * dash / length, 1);
    draw_line(wb_point(a.x + (b.x - a.x) * from, a.y + (b.y - a.y) * from),
              wb_point(a.x + (b.x - a.x) * to, a.y + (b.y - a.y) * to), width, colour);
  }
}

void draw_ring(wb_point_t centre, float radius, float width, wb_colour_t colour)
{
  enum { SIDES = 48 };
  for (int i = 0; i < SIDES; i++)
  {
    float a = 2 * (float)M_PI * i / SIDES, b = 2 * (float)M_PI * (i + 1) / SIDES;
    draw_line(wb_point(centre.x + cosf(a) * radius, centre.y + sinf(a) * radius),
              wb_point(centre.x + cosf(b) * radius, centre.y + sinf(b) * radius), width, colour);
  }
}

void draw_sprite(wb_sprite_t* sprite, wb_point_t at, wb_colour_t tint)
{
  add_mesh(wb_sprite_render_to_mesh(sprite), at, wb_rect(0, 0, 1, 1), tint);
}

// ---- Text ----

float text_width(font_t font, const char* text)
{
  return wb_font_text_width(fonts[font].font, text, heights[font]);
}

float draw_text(font_t font, const char* text, wb_point_t baseline, wb_colour_t colour)
{
  const baked_font_t* baked = &fonts[font];
  // Letters that start between two pixels would blur.
  wb_point_t start = wb_point(snapped(baseline.x), snapped(baseline.y));
  wb_mesh_remove_vertices(words);
  float width = wb_font_add_text(baked->font, words, text, baked->height, start, colour, NULL);
  add_mesh(words, wb_point(0, 0), wb_rect(baked->left, baked->top, baked->width, baked->tall), colour);
  return width;
}

void draw_text_in(font_t font, const char* text, wb_rect_t rect, align_t align, wb_colour_t colour)
{
  char shortened[160];
  float width = text_width(font, text);
  if (width > rect.size.width)
  {
    size_t length = strlen(text);
    if (length > sizeof(shortened) - 4) length = sizeof(shortened) - 4;
    do
    {
      if (length == 0) return;
      length--;
      while (length > 0 && (text[length] & 0xC0) == 0x80) // do not cut a letter in half
        length--;
      snprintf(shortened, sizeof(shortened), "%.*s…", (int)length, text);
      width = text_width(font, shortened);
    } while (width > rect.size.width);
    text = shortened;
  }
  float x = rect.origin.x;
  if (align == ALIGN_CENTRE) x += (rect.size.width - width) / 2;
  if (align == ALIGN_RIGHT) x += rect.size.width - width;
  float baseline = rect.origin.y + rect.size.height / 2 - heights[font] * 0.27f;
  draw_text(font, text, wb_point(x, baseline), colour);
}

// ---- Clip ----

wb_rect_t draw_clip(wb_rect_t rect)
{
  wb_rect_t before = clip;
  float left = fmaxf(rect.origin.x, clip.origin.x), bottom = fmaxf(rect.origin.y, clip.origin.y);
  float right = fminf(right_of(rect), right_of(clip)), top = fminf(top_of(rect), top_of(clip));
  draw_flush();
  clip = wb_rect(left, bottom, fmaxf(right - left, 0), fmaxf(top - bottom, 0));
  apply_clip();
  return before;
}

void draw_restore_clip(wb_rect_t rect)
{
  draw_flush();
  clip = rect;
  apply_clip();
}

static void apply_clip(void)
{
  glEnable(GL_SCISSOR_TEST);
  glScissor(roundf(clip.origin.x * pixels_per_point), roundf(clip.origin.y * pixels_per_point),
            roundf(clip.size.width * pixels_per_point), roundf(clip.size.height * pixels_per_point));
}

// ---- Helpers ----

// The rectangle is the part of the shared image that the mesh was made for.
static void add_mesh(const wb_mesh_t* mesh, wb_point_t at, wb_rect_t part, wb_colour_t tint)
{
  enum { AT_ONCE = 96 };
  wb_vertex_t positions[AT_ONCE];
  wb_uv_t uvs[AT_ONCE];
  wb_colour_t colours[AT_ONCE];
  const wb_vertex_t* from = wb_mesh_get_positions(mesh);
  const wb_uv_t* from_uvs = wb_mesh_get_uvs(mesh);
  int total = wb_mesh_vertex_count(mesh);
  for (int start = 0; start < total; start += AT_ONCE)
  {
    int count = total - start < AT_ONCE ? total - start : AT_ONCE;
    for (int i = 0; i < count; i++)
    {
      positions[i] = wb_vertex_xy(from[start + i].x + at.x, from[start + i].y + at.y);
      uvs[i].u = part.origin.x + from_uvs[start + i].u * part.size.width;
      uvs[i].v = part.origin.y + from_uvs[start + i].v * part.size.height;
      colours[i] = tint;
    }
    wb_mesh_add_vertices(batch, positions, uvs, colours, count);
  }
}

static void add_quad(const wb_point_t corners[4], const wb_uv_t uvs[4], wb_colour_t colour)
{
  static const int order[6] = {0, 1, 2, 0, 2, 3};
  wb_vertex_t positions[6];
  wb_uv_t places[6];
  wb_colour_t colours[6];
  for (int i = 0; i < 6; i++)
  {
    positions[i] = wb_vertex_xy(corners[order[i]].x, corners[order[i]].y);
    places[i] = uvs[order[i]];
    colours[i] = colour;
  }
  wb_mesh_add_vertices(batch, positions, places, colours, 6);
}

static float snapped(float points)
{
  return roundf(points * pixels_per_point) / pixels_per_point;
}
