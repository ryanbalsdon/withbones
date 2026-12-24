// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <withbones/types.h>
#include "animation_controller.h"
#include "json.h"
#include "storage.h"

typedef struct {
  int index;
  float start_offset;
} wb_selection_t;

WB_DEFINE_ARRAY(selections, wb_selection_t)
WB_DEFINE_ARRAY(animations, wb_animation_t*)

struct wb_animation_controller {
  selections_t selections;
  animations_t animations;
};

int wb_animation_controller_get_animation_index(wb_animation_controller_t* self, const char* animation_name);

wb_animation_controller_t* wb_animation_controller_alloc(void)
{
  return calloc(1, sizeof(wb_animation_controller_t));
}

wb_animation_controller_t* wb_animation_controller_reset(wb_animation_controller_t* self)
{
  for (int i = 0; i < self->animations.count; ++i) wb_animation_free(self->animations.items[i]);
  free(self->animations.items);
  free(self->selections.items);
  self->animations = (animations_t){0};
  self->selections = (selections_t){0};
  return self;
}

wb_animation_controller_t* wb_animation_controller_free(wb_animation_controller_t* self)
{
  wb_animation_controller_reset(self);
  free(self);
  return NULL;
}

static wb_animation_t* append_animation(wb_animation_controller_t* self)
{
  if (!animations_reserve_one(&self->animations)) return NULL;
  wb_animation_t* animation = wb_animation_alloc();
  if (animation) self->animations.items[self->animations.count++] = animation;
  return animation;
}

wb_animation_t* wb_animation_controller_new_animation(wb_animation_controller_t* self,
                                                      const char* animation_name)
{
  wb_animation_t* animation = append_animation(self);
  if (!animation) return NULL;
  wb_animation_set_name(animation, animation_name);
  return animation;
}

int wb_animation_controller_get_animation_index(wb_animation_controller_t* self, const char* animation_name)
{
  if (!animation_name) return -1;
  for (int i = 0; i < self->animations.count; i++)
  {
    wb_animation_t* animation = self->animations.items[i];
    if (strcmp(wb_animation_get_name(animation), animation_name) == 0)
    {
      return i;
    }
  }
  return -1;
}

wb_animation_t* wb_animation_controller_get_animation(wb_animation_controller_t* self,
                                                      const char* animation_name)
{
  int animation_index = wb_animation_controller_get_animation_index(self, animation_name);
  if (animation_index < 0) return NULL;
  return self->animations.items[animation_index];
}

int wb_animation_controller_animation_count(wb_animation_controller_t* self)
{
  return self->animations.count;
}

int wb_animation_controller_selection_count(wb_animation_controller_t* self)
{
  return self->selections.count;
}

static int selection_index(wb_animation_controller_t* self, int animation_index)
{
  for (int i = 0; i < self->selections.count; i++)
  {
    wb_selection_t* selection = &self->selections.items[i];
    if (selection->index == animation_index) return i;
  }
  return -1;
}

void wb_animation_controller_add_selection(wb_animation_controller_t* self, const char* animation_name,
                                           float start_time)
{
  int animation_index = wb_animation_controller_get_animation_index(self, animation_name);
  if (animation_index < 0 || selection_index(self, animation_index) >= 0) return;

  if (!selections_reserve_one(&self->selections)) return;
  self->selections.items[self->selections.count++] = (wb_selection_t){animation_index, start_time};
}

void wb_animation_controller_remove_selection(wb_animation_controller_t* self, const char* animation_name)
{
  int animation_index = wb_animation_controller_get_animation_index(self, animation_name);
  if (animation_index < 0) return;

  int index = selection_index(self, animation_index);
  if (index < 0) return;
  self->selections.count--;
  memmove(&self->selections.items[index], &self->selections.items[index + 1],
          (self->selections.count - index) * sizeof(*self->selections.items));
}

void wb_animation_controller_reset_selection(wb_animation_controller_t* self, const char* animation_name)
{
  self->selections.count = 0;
  wb_animation_controller_add_selection(self, animation_name, 0.0f);
}

void wb_animation_controller_update_current_frame(wb_animation_controller_t* self,
                                                  wb_frame_t current_frame[WB_KEYFRAME_TYPE_COUNT],
                                                  float current_time)
{
  // first, reset the frames
  for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++)
  {
    wb_frame_reset(&current_frame[i]);
    if (i == WB_KEYFRAME_TYPE_SCALE || i == WB_KEYFRAME_TYPE_COLOUR || i == WB_KEYFRAME_TYPE_ALPHA)
    {
      current_frame[i].x = 1.0f;
      current_frame[i].y = 1.0f;
      current_frame[i].z = 1.0f;
    }
  }

  for (int i = 0; i < self->selections.count; i++)
  {
    wb_selection_t* selection = &self->selections.items[i];
    wb_animation_t* animation = self->animations.items[selection->index];
    if (animation != NULL)
    {
      wb_frame_t current_animation_frame[WB_KEYFRAME_TYPE_COUNT];
      wb_animation_update_current_frame(animation, current_animation_frame,
                                        current_time + selection->start_offset);
      for (int i = 0; i < WB_KEYFRAME_TYPE_COUNT; i++)
      {
        if (i == WB_KEYFRAME_TYPE_SCALE || i == WB_KEYFRAME_TYPE_COLOUR || i == WB_KEYFRAME_TYPE_ALPHA)
          wb_frame_scale_frame(&current_frame[i], &current_animation_frame[i]);
        else
          wb_frame_add_frame(&current_frame[i], &current_animation_frame[i]);
      }
    }
  }
}

bool wb_animation_controller_to_json(wb_animation_controller_t* self, yyjson_mut_doc* doc,
                                     yyjson_mut_val* object)
{
  yyjson_mut_val* animations = yyjson_mut_obj_add_arr(doc, object, "animations");
  for (int i = 0; i < self->animations.count; i++)
  {
    yyjson_mut_val* animation = yyjson_mut_arr_add_obj(doc, animations);
    if (!animation || !wb_animation_to_json(self->animations.items[i], doc, animation)) return false;
  }
  return animations != NULL;
}

wb_animation_controller_t* wb_animation_controller_from_json(wb_animation_controller_t* self,
                                                             yyjson_val* object)
{
  wb_animation_controller_reset(self);
  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "animations"), i, count, data)
  {
    wb_animation_t* animation = append_animation(self);
    if (!animation || !wb_animation_from_json(animation, data)) return NULL;
  }

  return self;
}
