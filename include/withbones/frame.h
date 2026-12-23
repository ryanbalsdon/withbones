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
}wb_frame_t;

wb_frame_t* wb_frame_alloc(void);
wb_frame_t* wb_frame_reset(wb_frame_t* self);
wb_frame_t* wb_frame_free(wb_frame_t* self);

void wb_frame_add_frame(wb_frame_t* self, wb_frame_t* to_add);
void wb_frame_scale_frame(wb_frame_t* self, wb_frame_t* to_scale_by);

#endif /* WB_FRAME_H */
