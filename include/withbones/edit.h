#ifndef WB_EDIT_H
#define WB_EDIT_H

// Looks inside a sprite and changes any part of it, for programs like the editor. A
// program that only plays sprites does not need this.
//
// Layers are known here by their place in the sprite's list, counting from 0. Adding,
// moving or removing a layer can change the places of the others.

#include <withbones/sprite.h>

// Stands for no layer, where a place is expected.
enum { WB_NO_LAYER = -1 };

// ---- The image ----

// The path is relative to the sprite's own file. Pass NULL to have none. Returns false and changes
// nothing if it is too long.
bool wb_sprite_set_image_file(wb_sprite_t* self, const char* path);
// Set this before saving a sprite that was built in code, or everything is saved as a part of an
// image one pixel wide and high. It does not change how the sprite is drawn.
void wb_sprite_set_image_size(wb_sprite_t* self, wb_size_t size);
// In pixels of the image. Pass a width and height of 0 to have none. Returns false and changes nothing if it
// is not a size.
bool wb_sprite_set_frame_size(wb_sprite_t* self, wb_size_t size);

// ---- Layers ----

int wb_sprite_layer_count(const wb_sprite_t* self);
// Borrowed until layers are added, moved or removed.
wb_layer_t* wb_sprite_layer_at(const wb_sprite_t* self, int place);
// Returns WB_NO_LAYER if there is none.
int wb_sprite_find_layer(const wb_sprite_t* self, const char* name);

const char* wb_layer_get_name(const wb_layer_t* self);
// Its place, or WB_NO_LAYER.
int wb_layer_get_parent(const wb_layer_t* self);
// How far the layer is in front of its parent, or behind it if this is below 0. Its children come with it.
// Layers that end up with the same z are drawn in the order of the list.
int wb_layer_get_z(const wb_layer_t* self);
void wb_layer_set_z(wb_layer_t* self, int z);
// The children of a hidden layer still show.
bool wb_layer_is_hidden(const wb_layer_t* self);
void wb_layer_set_hidden(wb_layer_t* self, bool hidden);
// Its own, or WB_NO_ALPHA if it has its parent's.
float wb_layer_get_alpha(const wb_layer_t* self);

// A new layer has no picture. It is only a bone, which moves its children, until one of its
// corners is set. Without a picture its corners and outline mean nothing.
bool wb_layer_has_picture(const wb_layer_t* self);

typedef struct {
  wb_vertex_t position; // in the layer's shape, before anything moves it
  wb_uv_t uv;           // its place in the image, from (0, 0) at the lower left to (1, 1)
  int follows;          // another layer's place in the list, or WB_NO_LAYER for its own bone
  bool halfway;         // whether it goes between that bone and its own
} wb_corner_t;

wb_corner_t wb_layer_get_corner(const wb_layer_t* self, int corner);
wb_layout_t wb_layer_get_layout(const wb_layer_t* self);
// How the last draw moved the layer's bone, with its layout and every playing animation
// combined. Its alpha and z are the ones it was drawn with, so they include its parent's.
wb_vertex_t wb_layer_get_movement(const wb_layer_t* self, wb_keyframe_type_t type);
// Where the last draw put the layer's corners, even if the layer is hidden.
void wb_sprite_get_outline(const wb_sprite_t* self, int place, wb_point_t corners[4]);

// Returns false and changes nothing if the name is empty, too long or used by another layer.
bool wb_sprite_rename_layer(wb_sprite_t* self, int place, const char* name);
// Gives a layer another parent, or none with WB_NO_LAYER. Everything below it comes too.
// Returns false and changes nothing if the parent is the layer itself or below it, or if
// memory runs out.
bool wb_sprite_move_layer(wb_sprite_t* self, int place, int parent);
// Removes a layer and everything below it, with their animations. Corners that followed any
// of them go back to their own bones. Returns false if memory runs out.
bool wb_sprite_remove_layer(wb_sprite_t* self, int place);
// Puts every layer straight after its parent and the layers below its earlier siblings. Files
// keep them in this order, so this shows a sprite as it will be once it is saved and loaded.
// Returns false if memory runs out.
bool wb_sprite_sort_layers(wb_sprite_t* self);

// ---- Animations ----

// Counts each name once, however many layers have it.
int wb_sprite_animation_count(const wb_sprite_t* self);
// Borrowed until animations are added, renamed or removed.
const char* wb_sprite_animation_name(const wb_sprite_t* self, int index);
// Whether one layer has it.
bool wb_sprite_has_animation(const wb_sprite_t* self, const char* name, int layer);
// These change the animation in every layer that has it. Renaming returns false if the name
// is empty, too long or already used.
bool wb_sprite_rename_animation(wb_sprite_t* self, const char* name, const char* new_name);
void wb_sprite_remove_animation(wb_sprite_t* self, const char* name);
bool wb_sprite_is_animation_looping(const wb_sprite_t* self, const char* name);

// ---- Keyframes. They belong to one animation of one layer, and are in order of time ----
//
// Those at the same time are in the order they were added.

// Zero if the layer does not have the animation.
int wb_sprite_keyframe_count(const wb_sprite_t* self, const char* animation, int layer);
// All of them at once, for reading many. This looks for the layer's animation once, and the others look for
// it every time. Writes how many there are. Borrowed until any keyframe or animation is added or removed.
const wb_keyframe_t* wb_sprite_list_keyframes(const wb_sprite_t* self, const char* animation, int layer,
                                              int* count);
wb_keyframe_t wb_sprite_get_keyframe(const wb_sprite_t* self, const char* animation, int layer, int index);
// Returns its new index, because a different time can move it past others.
int wb_sprite_set_keyframe(wb_sprite_t* self, const char* animation, int layer, int index,
                           wb_keyframe_t keyframe);
void wb_sprite_remove_keyframe(wb_sprite_t* self, const char* animation, int layer, int index);
// What the animation gives a layer at a time, for one kind of movement. That is no movement
// if the layer does not have the animation, and WB_NO_ALPHA is no movement of alpha.
wb_vertex_t wb_sprite_sample_animation(const wb_sprite_t* self, const char* animation, int layer,
                                       wb_keyframe_type_t type, float time);

#endif
