// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_KEYFRAME_H
#define WB_KEYFRAME_H

/*
 wb_keyframe
 Animation Data

 This is a helper class for wb_sprite_t.

 */

#include <stdbool.h>

// These are used as array indexes, so they must begin with 0.
typedef enum {
  WB_KEYFRAME_TYPE_TRANSLATION = 0,
  WB_KEYFRAME_TYPE_ROTATION,
  WB_KEYFRAME_TYPE_ROTATION_CENTRE,
  WB_KEYFRAME_TYPE_SCALE,
  WB_KEYFRAME_TYPE_COLOUR,
  WB_KEYFRAME_TYPE_ALPHA,
  WB_KEYFRAME_TYPE_COUNT // This must always be last!
} wb_keyframe_type_t;

typedef struct {
  bool active;
  bool ease_in;
  bool ease_out;
  float x;
  float y;
  float z;

  int type;

  float time;
} wb_keyframe_t;

wb_keyframe_t* wb_keyframe_alloc(void);
wb_keyframe_t* wb_keyframe_reset(wb_keyframe_t* self);
wb_keyframe_t* wb_keyframe_free(wb_keyframe_t* self);

#endif /* WB_KEYFRAME_H */
