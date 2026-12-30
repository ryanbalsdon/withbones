#ifndef EDITOR_KEYS_H
#define EDITOR_KEYS_H

// Keyframes, animations and which keyframes are selected. All of this is about the chosen
// animation, at the current time.

#include "project.h"

extern const char* const movement_names[WB_KEYFRAME_TYPE_COUNT];

// ---- The pose at the current time ----

// How far the animation moves the layer from its layout.
wb_vertex_t keys_get_pose(int layer, wb_keyframe_type_t type);
// Changes the keyframe at this time, or makes one.
void keys_set_pose(int layer, wb_keyframe_type_t type, wb_vertex_t value);
// How solid an animation makes the layer, which can come from its layout or its parent. An empty
// name means no animation.
float keys_find_alpha(int layer, const char* animation, float time);
// The time to draw, which is just before the end if the animation would start again there.
float keys_drawn_time(const char* animation, float time);

// ---- Find ----

// Returns an index, or -1.
int keys_find(const char* animation, int layer, wb_keyframe_type_t type, float time);
wb_keyframe_t keys_get(int layer, int index);
int keys_count(int layer);
// All of the layer's keyframes, for reading many. Borrowed until any are added or removed.
const wb_keyframe_t* keys_list(int layer, int* count);
// The nearest time with a keyframe of the selected layer, or of any layer if none is
// selected. Goes forwards or backwards, and returns the same time if there are no more.
float keys_next_time(float time, int direction);

// ---- Select. These keyframes are all in the chosen animation ----

typedef struct {
  int layer, index;
} key_place_t;

// They are in order of layer and then index.
int keys_selected_count(void);
key_place_t keys_selected(int i);
bool keys_is_selected(int layer, int index);
void keys_select(int layer, int index);
void keys_unselect(int layer, int index);
void keys_select_all(void);
void keys_forget_selection(void);
bool keys_share_easing(void);

// ---- Change ----

// Moves the selected ones in time. Call keys_start_move first, and then keys_move with how
// far they are from where they started. It returns how far they could go. Any keyframes that they land on are
// replaced when keys_finish_move is called.
void keys_start_move(void);
float keys_move(float seconds);
// Where that puts one that was at this time.
float keys_moved_time(float before, float seconds);
void keys_finish_move(void);
void keys_remove_selected(void);
void keys_remove(int layer, int index);
void keys_set_easing(wb_easing_t easing);
void keys_copy(void);
// Puts the first one at the current time.
void keys_paste(void);
// Gives the end of the animation the same pose as the start, for every layer.
void keys_match_ends(void);

// ---- Animations ----

// These give every layer the animation, and select it.
void keys_add_animation(void);
void keys_duplicate_animation(void);
void keys_rename_animation(const char* name);
void keys_remove_animation(void);
void keys_set_length(float seconds);

#endif
