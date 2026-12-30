#ifndef EDITOR_THEME_H
#define EDITOR_THEME_H

// The editor's colours.

#include <withbones/types.h>

// From a web colour, such as 0xFF8000 for orange.
static inline wb_colour_t colour(unsigned int hex)
{
  return (wb_colour_t){(hex >> 16 & 0xFF) / 255.0f, (hex >> 8 & 0xFF) / 255.0f, (hex & 0xFF) / 255.0f, 1};
}

static inline wb_colour_t faded(wb_colour_t colour, float alpha)
{
  colour.alpha *= alpha;
  return colour;
}

static inline wb_colour_t mixed(wb_colour_t a, wb_colour_t b, float amount)
{
  return (wb_colour_t){a.red + (b.red - a.red) * amount, a.green + (b.green - a.green) * amount,
                       a.blue + (b.blue - a.blue) * amount, a.alpha + (b.alpha - a.alpha) * amount};
}

#define COLOUR_BACK colour(0x1A2128)    // behind the sprite
#define COLOUR_OUTSIDE colour(0x10151A) // behind it, but outside its frame
#define COLOUR_PANEL colour(0x262F38)   // the areas around it
#define COLOUR_EDGE colour(0x12171C)    // between them
#define COLOUR_RAISED colour(0x43515F)  // buttons
#define COLOUR_FIELD colour(0x182027)   // places to type
#define COLOUR_TEXT colour(0xEEF2F5)
#define COLOUR_QUIET colour(0x9BAAB8) // text that matters less
#define COLOUR_FAINT colour(0x60707F)
#define COLOUR_ACCENT colour(0xE5533D) // red
#define COLOUR_CREAM colour(0xFFE6B8)
#define COLOUR_DANGER colour(0xC93A3A)
#define COLOUR_SELECTED colour(0xFFC94D)

#endif
