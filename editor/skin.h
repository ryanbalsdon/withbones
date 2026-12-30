#ifndef EDITOR_SKIN_H
#define EDITOR_SKIN_H

// The parts that the interface is made of. All of them are WithBones sprites.
//
// The art is in assets/skin.png, and is white so that it can be tinted. Hover and press go
// from 0 to 1, and each is an animation that plays that far.

#include "draw.h"

// Rectangles of any size. Their corners keep their shape.
typedef enum {
  PLATE_RAISED,
  PLATE_FLAT,
  PLATE_INSET,
  PLATE_RING,
  PLATE_SHADOW,
  PLATE_PILL,
  PLATE_COUNT
} plate_t;

// In the order of the art.
typedef enum {
  ICON_PLUS,
  ICON_FOLDER,
  ICON_DISK,
  ICON_UNDO,
  ICON_REDO,
  ICON_EYE,
  ICON_EYE_SHUT,
  ICON_BIN,
  ICON_MOVE,
  ICON_ROTATE,
  ICON_SCALE,
  ICON_PIVOT,
  ICON_PLAY,
  ICON_PAUSE,
  ICON_TO_START,
  ICON_TO_END,
  ICON_PREVIOUS,
  ICON_NEXT,
  ICON_LOOP,
  ICON_SCISSORS,
  ICON_FIGURE,
  ICON_FILM,
  ICON_CHEVRON,
  ICON_CHECK,
  ICON_CROSS,
  ICON_LINK,
  ICON_COPY,
  ICON_MAGNET,
  ICON_GHOSTS,
  ICON_PICTURE,
  ICON_FIT,
  ICON_MORE,
  ICON_HELP,
  ICON_FORWARD,
  ICON_BACKWARD,
  ICON_FLAG,
  ICON_BONE,
  ICON_KEY, // one for each kind of keyframe, in the order of wb_keyframe_type_t
  ICON_COUNT = ICON_KEY + WB_KEYFRAME_TYPE_COUNT,
  ICON_NONE = -1
} icon_t;

bool skin_load(void);

void skin_plate(plate_t plate, wb_rect_t rect, wb_colour_t colour, float hover, float press);
void skin_icon(icon_t icon, wb_point_t centre, float size, wb_colour_t colour, float hover, float press);
// Turned counterclockwise, in degrees.
void skin_turned_icon(icon_t icon, wb_point_t centre, float size, wb_colour_t colour, float angle);
// A round handle to drag. It grows when the mouse is over it.
void skin_knob(wb_point_t centre, wb_colour_t colour, float hover, float press);
// Slides from off, at 0, to on, at 1. Its size is SWITCH_WIDTH by SWITCH_HEIGHT.
void skin_switch(wb_point_t lower_left, wb_colour_t off, wb_colour_t on, float amount, float hover);

enum { SWITCH_WIDTH = 30, SWITCH_HEIGHT = 18 };

#endif
