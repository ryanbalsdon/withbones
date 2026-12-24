/*
 *    Copyright 2012 Ryan Balsdon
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

#include <stdlib.h>
#include <withbones/frame.h>

wb_frame_t* wb_frame_alloc(void) {
  wb_frame_t* self = (wb_frame_t*)calloc(1, sizeof(wb_frame_t));
  return self;
}
wb_frame_t* wb_frame_reset(wb_frame_t* self) {
  self->x = 0.0f;
  self->y = 0.0f;
  self->z = 0.0f;

  return self;
}
wb_frame_t* wb_frame_free(wb_frame_t* self) {
  free(self);
  return NULL;
}

void wb_frame_add_frame(wb_frame_t* self, wb_frame_t* to_add) {
  self->x += to_add->x;
  self->y += to_add->y;
  self->z += to_add->z;
}

void wb_frame_scale_frame(wb_frame_t* self, wb_frame_t* to_scale_by) {
  self->x *= to_scale_by->x;
  self->y *= to_scale_by->y;
  self->z *= to_scale_by->z;
}
