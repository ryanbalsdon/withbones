// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_ANIMATION_CONTROLLER_H
#define WB_ANIMATION_CONTROLLER_H

/*
 wb_animation_controller
 Animation Data Controller

 This is a helper class for wb_sprite_t.
 */

#include <withbones/animation.h>

typedef struct wb_animation_controller wb_animation_controller_t;

wb_animation_controller_t* wb_animation_controller_alloc(void);
wb_animation_controller_t* wb_animation_controller_reset(wb_animation_controller_t* self);
wb_animation_controller_t* wb_animation_controller_free(wb_animation_controller_t* self);

wb_animation_t* wb_animation_controller_new_animation(wb_animation_controller_t* self,
                                                      const char* animation_name);
wb_animation_t* wb_animation_controller_get_animation(wb_animation_controller_t* self,
                                                      const char* animation_name);
int wb_animation_controller_animation_count(wb_animation_controller_t* self);

// Adding an already selected animation keeps its original offset and applies it only once.
void wb_animation_controller_add_selection(wb_animation_controller_t* self, const char* animation_name,
                                           float start_time);
void wb_animation_controller_remove_selection(wb_animation_controller_t* self, const char* animation_name);
void wb_animation_controller_reset_selection(wb_animation_controller_t* self, const char* animation_name);
int wb_animation_controller_selection_count(wb_animation_controller_t* self);

void wb_animation_controller_update_current_frame(wb_animation_controller_t* self,
                                                  wb_frame_t current_frame[WB_KEYFRAME_TYPE_COUNT],
                                                  float current_time);

#endif /* WB_ANIMATION_CONTROLLER_H */
