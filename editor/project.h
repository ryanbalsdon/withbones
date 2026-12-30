#ifndef EDITOR_PROJECT_H
#define EDITOR_PROJECT_H

// The sprite being edited, and what is selected in it.
//
// The sprite itself is the document. There is no other copy of its layers or keyframes, so
// what you see is what a game will load. After changing it, call project_changed. Once the
// mouse lets go, everything since the last time becomes one step to undo.

#include <withbones/edit.h>
#include "files.h"

typedef enum {
  MODE_CUT,    // choose the pieces of the picture
  MODE_LAYOUT, // put them where they go
  MODE_ANIMATE // move them from there, over time
} editor_mode_t;

typedef struct {
  wb_sprite_t* sprite; // never NULL. Its scale is 1 here, and file_scale is what is saved
  wb_texture_t* texture;
  float file_scale;
  bool is_picture_named; // the sprite's name for its picture was typed, so saving leaves it alone
  wb_point_t shift;      // how far project_shift has moved the sprite since it was opened
  char path[PATH_SIZE], picture_path[PATH_SIZE]; // empty until there is one

  editor_mode_t mode;
  wb_keyframe_type_t tool;      // which kind of movement dragging makes
  int layer;                    // the selected one's place, or WB_NO_LAYER
  char animation[WB_NAME_SIZE]; // empty if there are none
  float time;
  bool is_playing, shows_ghosts;
} project_t;

extern project_t project;

bool project_start(void);
bool project_has_picture(void);

// ---- Places ----
//
// The editor measures places right and up from the lower left of the picture, which is 1 wide, as the
// library does. People see the numbers that are in the file, which are pixels right and down from its
// upper left.

// How high the picture is, if it is 1 wide. Without a picture this is 1.
float project_picture_height(void);
// How many pixels wide it is in the file.
float project_pixels(void);
wb_point_t project_place_to_pixels(wb_point_t place);
wb_point_t project_place_from_pixels(wb_point_t pixels);
wb_point_t project_distance_to_pixels(wb_point_t distance);
wb_point_t project_distance_from_pixels(wb_point_t pixels);

// ---- Files ----

void project_new(void);
// Also looks for the picture that belongs to it. If the file is not a sprite, this says why,
// changes nothing and returns false.
bool project_open(const char* path);
// Opens a copy of the skeleton that is built in. It has not been saved anywhere yet.
void project_open_example(void);
// Puts a picture in this project. Returns false if it is not one.
bool project_open_picture(const char* path);
// The name of the picture in the sprite's file, or what it will be. Empty if there is none. It is a path from
// the folder of that file.
void project_get_picture_name(char name[PATH_SIZE]);
// Opens the picture with that name too, if there is one.
void project_name_picture(const char* name);
bool project_save(const char* path);
bool project_has_unsaved_changes(void);

// ---- Changes ----

// The words are for the undo button, such as "Move left arm".
void project_changed(const char* format, ...) __attribute__((format(printf, 1, 2)));
// Call this once per frame, after everything else.
void project_finish_frame(bool is_mouse_held);
// These give what would be undone or redone, or NULL.
const char* project_undo_name(void);
const char* project_redo_name(void);
// Moves every layer that has no parent, and so the whole sprite. The view follows it, so that it stays where
// it is on the screen.
void project_shift(wb_point_t distance);
// Goes back to how the sprite was before a change that is still going on. A drag can call this
// and then make the whole change again, so that nothing drifts. Layers can move in memory.
void project_restart_change(void);
void project_undo(void);
void project_redo(void);

// ---- Selection ----

void project_select(int layer);
void project_select_named(const char* name);
// Borrowed. Empty if there is no such layer.
const char* project_layer_name(int layer);
// Whether it has no picture, and only moves the layers below it.
bool project_is_bone(int layer);
void project_set_mode(editor_mode_t mode);
void project_select_animation(const char* name);

// Makes "arm 3" from "arm" or "arm 2", for names that have to be different.
void project_number_name(const char* name, int number, char numbered[WB_NAME_SIZE]);

// ---- Play ----

// Playing from the end starts again from the beginning.
void project_play_or_pause(void);

// ---- Messages ----

// Shows a short message for a few seconds.
void project_say(const char* format, ...) __attribute__((format(printf, 1, 2)));
// Returns NULL if there is none. The age is in seconds.
const char* project_message(float* age);

#endif
