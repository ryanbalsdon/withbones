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

#include <withbones/keyframe.h>
#include "json.h"
#include <withbones/types.h>
#include <stdlib.h>

wb_keyframe_t* wb_keyframe_alloc(void)
{
  wb_keyframe_t* keyframe = (wb_keyframe_t*)calloc(1, sizeof(wb_keyframe_t));

  if (keyframe) keyframe->active = YES;

  return keyframe;
}

wb_keyframe_t* wb_keyframe_reset(wb_keyframe_t* self)
{
  self->active = YES;
  self->ease_in = NO;
  self->ease_out = NO;
  self->x = 0.0f;
  self->y = 0.0f;
  self->z = 0.0f;

  self->time = 0.0f;

  self->type = 0;

  return self;
}

wb_keyframe_t* wb_keyframe_free(wb_keyframe_t* self)
{
  free(self);
  return NULL;
}

bool wb_keyframe_to_json(const wb_keyframe_t* self, yyjson_mut_doc* doc, yyjson_mut_val* object)
{
  return yyjson_mut_obj_add_float(doc, object, "x", self->x) &&
         yyjson_mut_obj_add_float(doc, object, "y", self->y) &&
         yyjson_mut_obj_add_float(doc, object, "z", self->z) &&
         yyjson_mut_obj_add_float(doc, object, "time", self->time) &&
         yyjson_mut_obj_add_int(doc, object, "active", self->active) &&
         yyjson_mut_obj_add_int(doc, object, "easeIn", self->ease_in) &&
         yyjson_mut_obj_add_int(doc, object, "easeOut", self->ease_out) &&
         yyjson_mut_obj_add_int(doc, object, "type", self->type);
}

wb_keyframe_t* wb_keyframe_from_json(wb_keyframe_t* self, yyjson_val* object)
{
  self->x = wb_get_float(object, "x");
  self->y = wb_get_float(object, "y");
  self->z = wb_get_float(object, "z");
  self->time = wb_get_float(object, "time");

  self->active = wb_get_int(object, "active");
  self->ease_in = wb_get_int(object, "easeIn");
  self->ease_out = wb_get_int(object, "easeOut");

  self->type = wb_get_int(object, "type");

  return self;
}
