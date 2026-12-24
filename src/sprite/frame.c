// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#include <stdlib.h>
#include <withbones/frame.h>

wb_frame_t* wb_frame_alloc(void)
{
  wb_frame_t* self = (wb_frame_t*)calloc(1, sizeof(wb_frame_t));
  return self;
}
wb_frame_t* wb_frame_reset(wb_frame_t* self)
{
  self->x = 0.0f;
  self->y = 0.0f;
  self->z = 0.0f;

  return self;
}
wb_frame_t* wb_frame_free(wb_frame_t* self)
{
  free(self);
  return NULL;
}

void wb_frame_add_frame(wb_frame_t* self, wb_frame_t* to_add)
{
  self->x += to_add->x;
  self->y += to_add->y;
  self->z += to_add->z;
}

void wb_frame_scale_frame(wb_frame_t* self, wb_frame_t* to_scale_by)
{
  self->x *= to_scale_by->x;
  self->y *= to_scale_by->y;
  self->z *= to_scale_by->z;
}
