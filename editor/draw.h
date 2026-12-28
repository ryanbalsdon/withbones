#ifndef EDITOR_DRAW_H
#define EDITOR_DRAW_H

// Draws the editor's interface. Everything is measured in points, from the lower left.
//
// The skin, every letter and a patch of plain white share one texture. That lets a whole
// frame collect in one mesh, which draw_flush puts on the screen. Anything that wears
// another texture, such as the sprite being edited, has to be drawn after a flush.

#include <stdbool.h>
#include <withbones/sprite.h>

typedef enum { FONT_SMALL, FONT_BODY, FONT_BRAND, FONT_COUNT } font_t;
typedef enum { ALIGN_LEFT, ALIGN_CENTRE, ALIGN_RIGHT } align_t;

// The shared image is this many pixels square, and drawn at two pixels to a point.
enum { SHEET_SIZE = 1024, SHEET_POINTS = SHEET_SIZE / 2 };

// Builds the shared image. The scale is how many pixels the screen has for each point.
bool draw_load(float scale);
void draw_start_frame(wb_size_t window, float scale);
void draw_flush(void);

void draw_rect(wb_rect_t rect, wb_colour_t colour);
// With smooth edges, at any angle.
void draw_line(wb_point_t a, wb_point_t b, float width, wb_colour_t colour);
void draw_dashed_line(wb_point_t a, wb_point_t b, float width, wb_colour_t colour);
void draw_ring(wb_point_t centre, float radius, float width, wb_colour_t colour);
// Fills any four corners, which go around the shape in order.
void draw_quad(const wb_point_t corners[4], wb_colour_t colour);
// A sprite that is cut from the shared image.
void draw_sprite(wb_sprite_t* sprite, wb_point_t at, wb_colour_t tint);

float text_width(font_t font, const char* text);
// The baseline is what the letters stand on. Returns the width.
float draw_text(font_t font, const char* text, wb_point_t baseline, wb_colour_t colour);
// In the middle of the rectangle's height. Text that is too long ends in dots.
void draw_text_in(font_t font, const char* text, wb_rect_t rect, align_t align, wb_colour_t colour);

// Hides whatever is outside the rectangle, until it is put back. Returns the one before.
wb_rect_t draw_clip(wb_rect_t rect);
void draw_restore_clip(wb_rect_t rect);

// Draws a mesh that wears another texture, moved and enlarged. Flushes first.
void draw_picture(wb_mesh_t* mesh, const wb_texture_t* texture, wb_point_t origin, float zoom);

#endif
