/*
 *    Copyright 2014 Ryan Balsdon
 *
 *    This file is part of the WithBones libraries.
 *
 *    WithBones is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation, either version 3 of the License, or
 *    (at your option) any later version.
 *
 *    WithBones is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with WithBones.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef WB_KEYFRAME_H
#define WB_KEYFRAME_H

/*
 wb_keyframe
 Animation Data

 This is a helper class for wb_sprite_t.

 */

// This are used as array indexes so must begine with 0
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
  int active;
  int ease_in;
  int ease_out;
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
