#ifndef EDITOR_PIECES_H
#define EDITOR_PIECES_H

// Adds, removes and arranges the sprite's layers. Each of these is one step to undo.

#include "project.h"

// Selects the new piece. The rectangle is in the picture.
void pieces_add(wb_rect_t rect);
// Selects the new bone, which is a layer without a picture.
void pieces_add_bone(void);
// Cuts out a picture for the selected bone.
void pieces_give_picture(wb_rect_t rect);
// Copies the selected layer, with its corners, layout and every keyframe.
void pieces_duplicate(void);
// Removes the selected layer and everything below it.
void pieces_remove(void);
void pieces_rename(int layer, const char* name);
// Keeps the layer where it is in the layout, and as far in front.
void pieces_set_parent(int layer, int parent);
bool pieces_is_below(int layer, int ancestor);
// These change z, so the layers below it come too. While animating they set a keyframe.
//
// Goes past the next one that it touches.
void pieces_bring_forward(int layer);
void pieces_send_backward(int layer);
// Goes past every other layer.
void pieces_bring_to_front(int layer);
void pieces_send_to_back(int layer);
// Makes the corners of two layers that touch in the layout move together, by having the
// child's follow the parent's bone. Returns how many it joined.
int pieces_join_to_parent(int layer);

#endif
