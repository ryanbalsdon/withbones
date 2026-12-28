// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// How an animation controller works
//
// A controller is the link between a layer and its animations. It holds all of the
// layer's animations and knows which are selected.
//
// wb_animation_controller_sample samples each selected animation and
// combines them into one result for the layer. Movements add up and scales multiply.

#include <stdlib.h>
#include <string.h>
#include "animation_controller.h"
#include "json.h"
#include "storage.h"

typedef struct {
  int index;          // of the animation in the controller's list
  float start_offset; // in seconds, added to the time it is sampled at
} wb_selection_t;

WB_DEFINE_ARRAY(selections, wb_selection_t)

WB_DEFINE_ARRAY(animations, wb_animation_t*)

struct wb_animation_controller {
  selections_t selections;
  animations_t animations;
};

static wb_vertex_t combine(wb_keyframe_type_t type, wb_vertex_t a, wb_vertex_t b);
static wb_animation_t* append_animation(wb_animation_controller_t* self);
static int animation_index_of(wb_animation_controller_t* self, const char* animation_name);
static int selection_index(wb_animation_controller_t* self, int animation_index);

// ---- Create and free ----

wb_animation_controller_t* wb_animation_controller_alloc(void)
{
  return calloc(1, sizeof(wb_animation_controller_t));
}

wb_animation_controller_t* wb_animation_controller_free(wb_animation_controller_t* self)
{
  if (self == NULL) return NULL;
  for (int i = 0; i < animations_count(&self->animations); ++i)
    wb_animation_free(animations_get(&self->animations, i));
  animations_free(&self->animations);
  selections_free(&self->selections);
  free(self);
  return NULL;
}

// ---- Combine ----

void wb_animation_controller_sample(wb_animation_controller_t* self, float time,
                                    wb_vertex_t movements[WB_KEYFRAME_TYPE_COUNT])
{
  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
    movements[type] = wb_animation_no_movement(type);

  for (int i = 0; i < selections_count(&self->selections); i++)
  {
    const wb_selection_t* selection = selections_at(&self->selections, i);
    wb_animation_t* animation = animations_get(&self->animations, selection->index);
    wb_vertex_t added[WB_KEYFRAME_TYPE_COUNT];
    wb_animation_sample(animation, time + selection->start_offset, added);
    for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
      movements[type] = combine(type, movements[type], added[type]);
  }
}

// ---- Select ----

// Does nothing if the animation is missing or already selected.
void wb_animation_controller_add_selection(wb_animation_controller_t* self, const char* animation_name,
                                           float start_offset)
{
  int animation_index = animation_index_of(self, animation_name);
  if (animation_index < 0) return;
  if (selection_index(self, animation_index) >= 0) return;
  selections_add(&self->selections, (wb_selection_t){animation_index, start_offset});
}

// Selects this animation and no others.
void wb_animation_controller_reset_selection(wb_animation_controller_t* self, const char* animation_name)
{
  selections_shrink_to(&self->selections, 0);
  wb_animation_controller_add_selection(self, animation_name, 0.0f);
}

// ---- Build ----

wb_animation_t* wb_animation_controller_new_animation(wb_animation_controller_t* self,
                                                      const char* animation_name)
{
  wb_animation_t* animation = append_animation(self);
  if (animation == NULL) return NULL;
  wb_animation_set_name(animation, animation_name);
  return animation;
}

wb_animation_t* wb_animation_controller_get_animation(wb_animation_controller_t* self,
                                                      const char* animation_name)
{
  int animation_index = animation_index_of(self, animation_name);
  if (animation_index < 0) return NULL;
  return animations_get(&self->animations, animation_index);
}

// ---- Load and save ----

bool wb_animation_controller_to_json(wb_animation_controller_t* self, yyjson_mut_doc* doc,
                                     yyjson_mut_val* object)
{
  yyjson_mut_val* animations = yyjson_mut_obj_add_arr(doc, object, "animations");
  for (int i = 0; i < animations_count(&self->animations); i++)
  {
    yyjson_mut_val* animation = yyjson_mut_arr_add_obj(doc, animations);
    if (animation == NULL) return false;
    if (!wb_animation_to_json(animations_get(&self->animations, i), doc, animation)) return false;
  }
  return animations != NULL;
}

wb_animation_controller_t* wb_animation_controller_from_json(wb_animation_controller_t* self,
                                                             yyjson_val* object)
{
  size_t i, count;
  yyjson_val* data;
  yyjson_arr_foreach(yyjson_obj_get(object, "animations"), i, count, data)
  {
    wb_animation_t* animation = append_animation(self);
    if (animation == NULL) return NULL;
    if (wb_animation_from_json(animation, data) == NULL) return NULL;
  }

  return self;
}

// ---- Helpers ----

static wb_vertex_t combine(wb_keyframe_type_t type, wb_vertex_t a, wb_vertex_t b)
{
  if (type == WB_KEYFRAME_TYPE_SCALE) return (wb_vertex_t){.x = a.x * b.x, .y = a.y * b.y, .z = a.z * b.z};
  return (wb_vertex_t){.x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z};
}

static wb_animation_t* append_animation(wb_animation_controller_t* self)
{
  wb_animation_t* animation = wb_animation_alloc();
  if (animation == NULL) return NULL;
  if (!animations_add(&self->animations, animation)) return wb_animation_free(animation);
  return animation;
}

// These return -1 if there is none.

static int animation_index_of(wb_animation_controller_t* self, const char* animation_name)
{
  if (animation_name == NULL) return -1;
  for (int i = 0; i < animations_count(&self->animations); i++)
  {
    wb_animation_t* animation = animations_get(&self->animations, i);
    if (strcmp(wb_animation_get_name(animation), animation_name) == 0) return i;
  }
  return -1;
}

static int selection_index(wb_animation_controller_t* self, int animation_index)
{
  for (int i = 0; i < selections_count(&self->selections); i++)
  {
    if (selections_at(&self->selections, i)->index == animation_index) return i;
  }
  return -1;
}
