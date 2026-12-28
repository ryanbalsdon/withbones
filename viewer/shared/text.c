// One font for each style of text. text.h explains when they are baked. add_text
// turns a line of text into triangles.

#include "text.h"
#include <math.h>

// Room for each style's characters at its largest size, by the rule in withbones/font.h.
#define FONT_MEMORY(characters, pixels) ((characters) * 3 * (pixels) * (pixels) + 256 * 1024)
enum { TITLE_PIXELS = 160, LABEL_PIXELS = 72, CLOCK_PIXELS = 400 };
static unsigned char title_memory[FONT_MEMORY(9, TITLE_PIXELS)];
static unsigned char label_memory[FONT_MEMORY(95, LABEL_PIXELS)];
static unsigned char clock_memory[FONT_MEMORY(12, CLOCK_PIXELS)];

static struct {
  const char* characters; // NULL for all of ASCII
  unsigned char* memory;
  size_t memory_size;
  float largest; // in pixels. Beyond this it is stretched.
  float height, pixels;
  wb_font_t* font;
  int version;
} styles[TEXT_STYLE_COUNT] = {
    [TEXT_TITLE] = {"WithBones", title_memory, sizeof(title_memory), TITLE_PIXELS, 40, 40},
    [TEXT_LABEL] = {NULL, label_memory, sizeof(label_memory), LABEL_PIXELS, 20, 20},
    [TEXT_CLOCK] = {"0123456789:.", clock_memory, sizeof(clock_memory), CLOCK_PIXELS, 250, 250},
};

// The TrueType file, borrowed from the viewer.
static const void* file;

static void bake(text_style_t style);

bool load_text(const void* ttf)
{
  file = ttf;
  bool loaded = true;
  for (int style = 0; style < TEXT_STYLE_COUNT; ++style)
  {
    bake(style);
    loaded = loaded && styles[style].font;
  }
  return loaded;
}

float add_text(text_style_t style, wb_mesh_t* mesh, const char* text, wb_point_t baseline, wb_colour_t colour)
{
  return wb_font_add_text(styles[style].font, mesh, text, styles[style].height, baseline, colour, NULL);
}

float text_width(text_style_t style, const char* text)
{
  return wb_font_text_width(styles[style].font, text, styles[style].height);
}

float text_height(text_style_t style)
{
  return styles[style].height;
}

void set_text_size(text_style_t style, float height, float pixels_per_unit)
{
  styles[style].height = height;
  float pixels = fminf(fmaxf(roundf(height * pixels_per_unit), 6), styles[style].largest);
  if (pixels == styles[style].pixels) return;
  styles[style].pixels = pixels;
  bake(style);
}

wb_image_t text_image(text_style_t style)
{
  return wb_font_get_image(styles[style].font);
}

int text_version(text_style_t style)
{
  return styles[style].version;
}

static void bake(text_style_t style)
{
  styles[style].font = wb_font_bake(styles[style].memory, styles[style].memory_size, file,
                                    styles[style].pixels, styles[style].characters);
  ++styles[style].version;
}
