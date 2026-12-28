// Copyright 2014 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_SPRITE_H
#define WB_SPRITE_H

// A sprite is a picture cut into pieces that move on bones, like a paper puppet.
//
// Load one, choose an animation and a time, and draw it. wb_sprite_render_to_mesh
// gives you its triangles, and wb_sprite_render_at_point draws them with OpenGL.
//
// The pieces are called layers. You only need layers, animations and keyframes to
// build a sprite in code, or to attach something to one of its bones.

#include <withbones/matrix.h>
#include <withbones/mesh.h>
#include <stddef.h>

// The sprite owns its layers, animations and mesh, but not the texture it is drawn with.
// Pointers returned by the accessors are borrowed until reload or free.
typedef struct wb_sprite wb_sprite_t;
typedef struct wb_layer wb_layer_t;
typedef struct wb_animation wb_animation_t;

// The room for the name of a layer or an animation, including the zero at its end. Longer
// names are rejected, not cut short.
enum { WB_NAME_SIZE = 32 };

wb_sprite_t* wb_sprite_alloc(void);
wb_sprite_t* wb_sprite_free(wb_sprite_t* self);

// ---- Load and save ----

// Pass JSON text, not a file path. It holds a scale and a list of layers, the way
// wb_sprite_save writes them. A failed load returns NULL and leaves the sprite
// unchanged.
wb_sprite_t* wb_sprite_load(wb_sprite_t* self, const char* text);
// Writes null-terminated JSON and returns its length without the terminator.
// Writing needs temporary room after the text. Allow an extra 1 KB, plus six
// times the longest name and 32 bytes per level of nested layers.
// Returns 0 if the buffer is too small, a number is not finite or a name is
// not UTF-8. Texture, time and animation selections are not saved.
size_t wb_sprite_save(wb_sprite_t* self, char* buffer, size_t size);

// ---- Choose what to draw. Nothing moves until the next draw ----

// Plays this animation and no others.
void wb_sprite_reset_animation_selection(wb_sprite_t* self, const char* name);
// Plays this animation together with the ones already selected.
// Adding an already selected animation keeps its original offset and applies it only once.
void wb_sprite_add_animation_selection(wb_sprite_t* self, const char* name, float start_offset);
void wb_sprite_set_time(wb_sprite_t* self, float time);
void wb_sprite_set_scale(wb_sprite_t* self, float scale);

// Layers can have different lengths for the same animation. This gets the longest, or
// zero if there is none, and sets them all. Times are in seconds.
float wb_sprite_get_animation_length(wb_sprite_t* self, const char* name);
void wb_sprite_set_animation_length(wb_sprite_t* self, const char* name, float length);

// ---- Draw ----

// Rebuilds the sprite-owned mesh at the current time without an OpenGL context.
wb_mesh_t* wb_sprite_render_to_mesh(wb_sprite_t* self);

// Needs a current OpenGL context. Without a texture the sprite is plain white.
void wb_sprite_render_at_point(wb_sprite_t* self, wb_texture_t* texture, wb_point_t lower_left);

// ---- Build in code: layers ----

// Pass NULL for parent_layer_name to create a top-level layer. Returns NULL if the parent
// is missing, if the name is empty, too long or already used, or if memory runs out.
wb_layer_t* wb_sprite_add_layer(wb_sprite_t* self, const char* name, const char* parent_layer_name);
wb_layer_t* wb_sprite_get_layer(wb_sprite_t* self, const char* name);

// Which bone moves a corner of the layer.
//
// Independent corners move with the layer's own bone. Linked corners stick to its
// parent's bone or to a child's. A calf whose top corners are linked to the thigh,
// for example, stays attached to it when the knee bends.
//
// Corners that follow another bone go halfway between that and their own, which
// spreads a bend over both layers.
//
// Children are numbered in the order they were added. A corner that is linked to a
// missing child moves with its own bone. Files store these numbers, so keep the order.
typedef enum {
  WB_FOLLOW_MODE_INDEPENDENT = 0,
  WB_FOLLOW_MODE_LINK_PARENT,
  WB_FOLLOW_MODE_LINK_CHILD0,
  WB_FOLLOW_MODE_LINK_CHILD1,
  WB_FOLLOW_MODE_LINK_CHILD2,
  WB_FOLLOW_MODE_LINK_CHILD3,
  WB_FOLLOW_MODE_FOLLOW_PARENT,
  WB_FOLLOW_MODE_FOLLOW_CHILD0,
  WB_FOLLOW_MODE_FOLLOW_CHILD1,
  WB_FOLLOW_MODE_FOLLOW_CHILD2,
  WB_FOLLOW_MODE_FOLLOW_CHILD3,
  WB_FOLLOW_MODE_COUNT
} wb_follow_mode_t;

// Corners 0 and 1 are at the bottom and 2 and 3 are at the top. A corner's position
// is also its place in the image, from (0, 0) at the lower left to (1, 1).
void wb_layer_set_vertex(wb_layer_t* self, int corner, float x, float y, wb_follow_mode_t follow_mode);
// Where the layer's bone was when the sprite was last drawn, including the sprite's
// scale. Use it to attach other things to the bone. Borrowed until the layer is freed.
const wb_matrix_t* wb_layer_get_matrix(const wb_layer_t* self);

// ---- Build in code: animations ----
//
// An animation moves one layer. Its keyframes say where the layer is at certain
// times, one kind of movement at a time. Animations with the same name in several
// layers play together.

wb_animation_t* wb_sprite_add_animation(wb_sprite_t* self, const char* name, const char* layer_name);

// Files store these numbers, so keep the order.
typedef enum {
  WB_KEYFRAME_TYPE_TRANSLATION, // x and y
  WB_KEYFRAME_TYPE_ROTATION,    // z, in degrees counterclockwise
  WB_KEYFRAME_TYPE_ROTATION_CENTRE,
  WB_KEYFRAME_TYPE_SCALE,
  WB_KEYFRAME_TYPE_COUNT
} wb_keyframe_type_t;

typedef struct {
  int type;
  float time;
  float x, y, z;
  bool ease_in, ease_out; // arrive gently, leave gently
} wb_keyframe_t;

// Set the rest of the keyframe through the pointer. Returns NULL if memory runs out.
wb_keyframe_t* wb_animation_new_keyframe(wb_animation_t* self, wb_keyframe_type_t type, float time);
void wb_animation_set_looping(wb_animation_t* self, bool do_loop);

#endif
