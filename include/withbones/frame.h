// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_FRAME_H
#define WB_FRAME_H

/*
 wb_frame
 Animation Data

 This is a helper class for wb_sprite_t.

 There may be a performance boost to convert this to a struct.
 */

typedef struct {
  float x;
  float y;
  float z;
} wb_frame_t;

wb_frame_t* wb_frame_alloc(void);
wb_frame_t* wb_frame_reset(wb_frame_t* self);
wb_frame_t* wb_frame_free(wb_frame_t* self);

void wb_frame_add_frame(wb_frame_t* self, wb_frame_t* to_add);
void wb_frame_scale_frame(wb_frame_t* self, wb_frame_t* to_scale_by);

#endif /* WB_FRAME_H */
