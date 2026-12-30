// Copyright 2026 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See LICENSE.

// How a font works
//
// wb_font_bake draws every letter once, into one image. After that,
// wb_font_add_text turns text into rectangles that each show one letter's part of
// that image, which is cheap enough to do every frame.
//
// The font, its letters and its image fill the caller's memory from the start.
// What is left is scratch space for stb_truetype while it draws each letter.

#include <withbones/font.h>
#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <string.h>

// The caller's memory, handed out from the start.
typedef struct {
  unsigned char *next, *end;
  // stb does not check every allocation, so running out jumps back to bake.
  jmp_buf ran_out;
} arena_t;

static void* take(arena_t* arena, size_t size);

// Scratch space is given back after each letter, all at once.
#define STBTT_malloc(size, arena) take(arena, size)
#define STBTT_free(memory, arena) ((void)(memory), (void)(arena))
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../vendor/stb/stb_truetype.h"
#pragma GCC diagnostic pop

typedef struct {
  uint32_t character;
  int glyph;         // the font's own number for its shape
  float advance;     // from this letter to the next, in pixels
  int left, top;     // of its box from the baseline, in pixels with y down
  int width, height; // zero for a space
  int x, y;          // of its box in the image
} letter_t;

struct wb_font {
  stbtt_fontinfo info;       // stb_truetype's view of the font file
  float baked_height, scale; // in pixels, and from the file's units to pixels
  wb_image_t image;
  int count;
  letter_t letters[]; // sorted by character
};

// A clear border keeps neighbours apart and the edges smooth when text is turned.
enum { BORDER = 1 };

// What to bake when nobody says.
static const char printable[] = " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
                                "abcdefghijklmnopqrstuvwxyz{|}~";

static void add_box(const wb_font_t* self, wb_mesh_t* mesh, const letter_t* letter, float pen,
                    wb_colour_t colour, const wb_matrix_t* matrix);
static void add_letter(wb_font_t* self, arena_t* arena, uint32_t character);
static void make_room_for_letter(wb_font_t* self, arena_t* arena, int position);
static void arrange_letters(wb_font_t* self);
static void draw_letter(const wb_font_t* self, const letter_t* letter, unsigned char* pixels, arena_t* arena);
static const letter_t* next_letter(const wb_font_t* self, const char** text, const letter_t* previous,
                                   float* pen);
static const letter_t* find_letter(const wb_font_t* self, uint32_t character);
static int position_of(const letter_t* letters, int count, uint32_t character);
static uint32_t next_character(const char** text);
static int bytes_after(unsigned char first);

// ---- Bake ----

wb_font_t* wb_font_bake(void* memory, size_t size, const void* ttf, float height, const char* characters)
{
  if (memory == NULL || ttf == NULL) return NULL;
  if (!(height > 0 && height <= 4096)) return NULL; // this also turns away NaN
  arena_t arena = {.next = memory, .end = (unsigned char*)memory + size};
  if (setjmp(arena.ran_out) != 0) return NULL;

  wb_font_t* self = take(&arena, sizeof(*self));
  memset(self, 0, sizeof(*self));
  int start = stbtt_GetFontOffsetForIndex(ttf, 0);
  if (start < 0) return NULL;
  if (!stbtt_InitFont(&self->info, ttf, start)) return NULL;
  self->info.userdata = &arena;
  self->baked_height = height;
  self->scale = stbtt_ScaleForPixelHeight(&self->info, height);

  if (characters == NULL) characters = printable;
  while (*characters != '\0')
    add_letter(self, &arena, next_character(&characters));
  arrange_letters(self);

  // White everywhere, so that clear pixels do not darken the edges.
  size_t bytes = (size_t)self->image.width * self->image.height * 4;
  unsigned char* pixels = take(&arena, bytes);
  for (size_t i = 0; i < bytes; ++i)
    pixels[i] = i % 4 == 3 ? 0 : 255;
  self->image.pixels = pixels;

  unsigned char* const scratch = arena.next;
  for (int i = 0; i < self->count; ++i)
  {
    draw_letter(self, &self->letters[i], pixels, &arena);
    arena.next = scratch;
  }
  self->info.userdata = NULL;
  return self;
}

wb_image_t wb_font_get_image(const wb_font_t* self)
{
  return self->image;
}

// ---- Text ----

float wb_font_add_text(const wb_font_t* self, wb_mesh_t* mesh, const char* text, float height,
                       wb_point_t baseline, wb_colour_t colour, const wb_matrix_t* placement)
{
  const float size = height / self->baked_height;
  wb_mesh_increase_capacity_to(mesh, wb_mesh_vertex_count(mesh) + 6 * (int)strlen(text));

  // From baked pixels around the start of the baseline to where the text goes.
  wb_matrix_t matrix = placement != NULL ? *placement : wb_matrix_identity();
  wb_matrix_transform(&matrix, wb_vertex_xy(baseline.x, baseline.y), wb_vertex_xy(0, 0),
                      wb_vertex_xy(size, size), wb_vertex_z(0));

  float pen = 0;
  const letter_t* letter = next_letter(self, &text, NULL, &pen);
  while (letter != NULL)
  {
    if (letter->width > 0) add_box(self, mesh, letter, pen, colour, &matrix);
    letter = next_letter(self, &text, letter, &pen);
  }
  return pen * size;
}

float wb_font_text_width(const wb_font_t* self, const char* text, float height)
{
  float pen = 0;
  const letter_t* letter = next_letter(self, &text, NULL, &pen);
  while (letter != NULL)
    letter = next_letter(self, &text, letter, &pen);
  return pen * height / self->baked_height;
}

static void add_box(const wb_font_t* self, wb_mesh_t* mesh, const letter_t* letter, float pen,
                    wb_colour_t colour, const wb_matrix_t* matrix)
{
  // Two triangles, as columns and rows of the letter's box from its top left.
  static const int corners[6][2] = {{0, 1}, {1, 1}, {0, 0}, {0, 0}, {1, 1}, {1, 0}};
  const float image_width = self->image.width, image_height = self->image.height;
  wb_vertex_t positions[6];
  wb_uv_t uvs[6];
  wb_colour_t colours[6];
  for (int i = 0; i < 6; ++i)
  {
    int across = corners[i][0] * letter->width, down = corners[i][1] * letter->height;
    positions[i] = wb_vertex_xy(pen + letter->left + across, -(letter->top + down));
    wb_matrix_transform_vertex(matrix, &positions[i]);
    uvs[i] = (wb_uv_t){(letter->x + across) / image_width, (letter->y + down) / image_height};
    colours[i] = colour;
  }
  wb_mesh_add_vertices(mesh, positions, uvs, colours, 6);
}

// ---- Helpers for baking ----

static void add_letter(wb_font_t* self, arena_t* arena, uint32_t character)
{
  int position = position_of(self->letters, self->count, character);
  if (position < self->count && self->letters[position].character == character) return;

  letter_t letter = {.character = character, .glyph = stbtt_FindGlyphIndex(&self->info, (int)character)};
  int advance, bearing, right, bottom;
  stbtt_GetGlyphHMetrics(&self->info, letter.glyph, &advance, &bearing);
  letter.advance = advance * self->scale;
  stbtt_GetGlyphBitmapBox(&self->info, letter.glyph, self->scale, self->scale, &letter.left, &letter.top,
                          &right, &bottom);
  if (right > letter.left && bottom > letter.top)
  {
    letter.left -= BORDER;
    letter.top -= BORDER;
    letter.width = right + BORDER - letter.left;
    letter.height = bottom + BORDER - letter.top;
  }
  make_room_for_letter(self, arena, position);
  self->letters[position] = letter;
}

// The list is the last thing in the arena, so it can grow in place. Jumps back to
// wb_font_bake if there is no room.
static void make_room_for_letter(wb_font_t* self, arena_t* arena, int position)
{
  letter_t* place = &self->letters[position];
  unsigned char* end_of_list = (unsigned char*)&self->letters[self->count];
  if ((size_t)(arena->end - end_of_list) < sizeof(letter_t)) longjmp(arena->ran_out, 1);
  memmove(place + 1, place, (self->count - position) * sizeof(letter_t));
  self->count++;
  arena->next = end_of_list + sizeof(letter_t);
}

// Sets the letters out in rows, in an image that is roughly square.
static void arrange_letters(wb_font_t* self)
{
  float area = 0;
  int width = 1;
  for (int i = 0; i < self->count; ++i)
  {
    area += (float)self->letters[i].width * self->letters[i].height;
    if (self->letters[i].width > width) width = self->letters[i].width;
  }
  if (sqrtf(area) > width) width = (int)ceilf(sqrtf(area));

  int x = 0, y = 0, row_height = 1;
  for (int i = 0; i < self->count; ++i)
  {
    letter_t* letter = &self->letters[i];
    if (x + letter->width > width)
    {
      x = 0;
      y += row_height;
      row_height = 1;
    }
    letter->x = x;
    letter->y = y;
    x += letter->width;
    if (letter->height > row_height) row_height = letter->height;
  }
  self->image.width = width;
  self->image.height = y + row_height;
}

static void draw_letter(const wb_font_t* self, const letter_t* letter, unsigned char* pixels, arena_t* arena)
{
  if (letter->width == 0) return;
  int width = letter->width - 2 * BORDER, height = letter->height - 2 * BORDER;
  unsigned char* coverage = take(arena, (size_t)width * height);
  stbtt_MakeGlyphBitmap(&self->info, coverage, width, height, width, self->scale, self->scale, letter->glyph);
  for (int y = 0; y < height; ++y)
  {
    size_t row = (size_t)(letter->y + BORDER + y) * self->image.width + letter->x + BORDER;
    for (int x = 0; x < width; ++x)
      pixels[4 * (row + x) + 3] = coverage[y * width + x];
  }
}

// Jumps back to wb_font_bake if there is no room.
static void* take(arena_t* arena, size_t size)
{
  const size_t alignment = 16;
  size_t padding = -(uintptr_t)arena->next % alignment;
  size_t available = (size_t)(arena->end - arena->next);
  if (padding > available || size > available - padding) longjmp(arena->ran_out, 1);
  void* memory = arena->next + padding;
  arena->next += padding + size;
  return memory;
}

// ---- Helpers for reading text ----

// Steps to the next letter that was baked, or returns NULL at the end. The pen
// starts at zero and moves to where the letter goes, in baked pixels.
static const letter_t* next_letter(const wb_font_t* self, const char** text, const letter_t* previous,
                                   float* pen)
{
  while (**text != '\0')
  {
    const letter_t* letter = find_letter(self, next_character(text));
    if (letter == NULL) continue;
    if (previous != NULL)
      *pen += previous->advance +
              self->scale * stbtt_GetGlyphKernAdvance(&self->info, previous->glyph, letter->glyph);
    return letter;
  }
  if (previous != NULL) *pen += previous->advance;
  return NULL;
}

static const letter_t* find_letter(const wb_font_t* self, uint32_t character)
{
  int position = position_of(self->letters, self->count, character);
  bool found = position < self->count && self->letters[position].character == character;
  if (!found) return NULL;
  return &self->letters[position];
}

// Where the character is, or where it belongs if it is missing.
static int position_of(const letter_t* letters, int count, uint32_t character)
{
  int low = 0, high = count;
  while (low < high)
  {
    int middle = (low + high) / 2;
    if (letters[middle].character < character)
      low = middle + 1;
    else
      high = middle;
  }
  return low;
}

// How many more bytes a UTF-8 character has after its first, or -1 if none starts this way.
static int bytes_after(unsigned char first)
{
  if (first < 0x80) return 0;
  if (first >> 5 == 6) return 1;
  if (first >> 4 == 14) return 2;
  if (first >> 3 == 30) return 3;
  return -1;
}

// Reads one UTF-8 character and moves past it. Bytes that are not UTF-8 become
// the replacement character, one at a time.
static uint32_t next_character(const char** text)
{
  const unsigned char* bytes = (const unsigned char*)*text;
  const uint32_t smallest[] = {0, 0x80, 0x800, 0x10000};
  int extra = bytes_after(bytes[0]);
  uint32_t character = extra <= 0 ? bytes[0] : bytes[0] & (0x3F >> extra);
  // The terminator is not a continuation byte, so this never reads past it.
  for (int i = 1; i <= extra; ++i)
  {
    if (bytes[i] >> 6 != 2)
    {
      extra = -1;
      break;
    }
    character = character << 6 | (bytes[i] & 0x3F);
  }
  if (extra < 0 || character < smallest[extra] || character > 0x10FFFF || character >> 11 == 0x1B)
  {
    ++*text;
    return 0xFFFD;
  }
  *text += extra + 1;
  return character;
}
