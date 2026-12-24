// The viewers' text. Each style is baked at the size it has on screen, so it
// stays sharp, and again only when that size changes.

#ifndef VIEWER_TEXT_H
#define VIEWER_TEXT_H

#include <withbones/font.h>

typedef enum { TEXT_TITLE, TEXT_LABEL, TEXT_CLOCK, TEXT_STYLE_COUNT } text_style_t;

// The TrueType file is borrowed for as long as text is used.
bool load_text(const void* ttf);
// Height is in scene units.
void set_text_size(text_style_t style, float height, float pixels_per_unit);
float text_height(text_style_t style);

float text_width(text_style_t style, const char* text);
// Returns the width. The baseline starts at the left.
float add_text(text_style_t style, wb_mesh_t* mesh, const char* text, wb_point_t baseline,
               const float colour[4]);

wb_image_t text_image(text_style_t style);
// Goes up whenever the image is baked again.
int text_version(text_style_t style);

#endif
