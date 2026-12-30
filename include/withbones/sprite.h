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
// Pointers returned by the accessors are borrowed until reload or free. Those to layers
// also end when another layer is added.
typedef struct wb_sprite wb_sprite_t;
typedef struct wb_layer wb_layer_t;

// The room for the name of a layer or an animation, including the zero at its end. Longer
// names are rejected, not cut short.
enum { WB_NAME_SIZE = 32 };
// The same for the path of an image.
enum { WB_IMAGE_FILE_SIZE = 256 };

wb_sprite_t* wb_sprite_alloc(void);
wb_sprite_t* wb_sprite_free(wb_sprite_t* self);

// ---- Load and save ----

// Pass JSON text, not a file path. It holds the layers and animations, the way
// wb_sprite_save writes them. src/sprite/json.c shows what is in it. A failed load returns
// NULL and leaves the sprite unchanged.
wb_sprite_t* wb_sprite_load(wb_sprite_t* self, const char* text);
// Says what was wrong with the text the last time a load failed, and where. For example:
//
//   animation "wave": layer "hand": keyframes[2]: "time" is missing
//
// It is empty if the last load worked. Borrowed until the next load or free.
const char* wb_sprite_get_load_error(const wb_sprite_t* self);
// Writes null-terminated JSON and returns its length without the terminator.
// Writing needs temporary room after the text. Allow an extra 1 KB, plus six
// times the longest name or image file and 32 bytes per level of nested layers.
// Returns 0 if the buffer is too small, a number is not finite or a name is
// not UTF-8. Texture, time and animation selections are not saved.
size_t wb_sprite_save(wb_sprite_t* self, char* buffer, size_t size);

// The image that the sprite was cut from, as a path from the folder of the sprite's file. NULL if
// the file does not say. Nothing loads it for you, and you can draw the sprite with another image.
// Borrowed until the next load or free.
const char* wb_sprite_get_image_file(const wb_sprite_t* self);
// The size of that image in pixels, which is what places in the file are measured in. The sprite
// turns them into ratios, so it can be drawn with a larger or smaller copy.
wb_size_t wb_sprite_get_image_size(const wb_sprite_t* self);
// The part of the sprite's surroundings that is meant to be seen, such as the size of a picture of it. It is
// in pixels of that image too, and its upper left corner is where the image's is. Both are 0 if the file does
// not say. Nothing is moved, scaled or cut off to fit it.
wb_size_t wb_sprite_get_frame_size(const wb_sprite_t* self);

// ---- Choose what to draw. Nothing moves until the next draw ----

// Plays this animation and no others. Pass NULL to play none, which leaves every layer where
// its layout puts it.
void wb_sprite_reset_animation_selection(wb_sprite_t* self, const char* name);
// Plays this animation together with the ones already selected.
// Adding an already selected animation keeps its original offset and applies it only once.
void wb_sprite_add_animation_selection(wb_sprite_t* self, const char* name, float start_offset);
void wb_sprite_set_time(wb_sprite_t* self, float time);
void wb_sprite_set_scale(wb_sprite_t* self, float scale);
float wb_sprite_get_scale(const wb_sprite_t* self);

// Layers can have different lengths for the same animation. This gets the longest, or
// zero if there is none, and sets them all. Files only have the longest. Times are in seconds.
float wb_sprite_get_animation_length(wb_sprite_t* self, const char* name);
void wb_sprite_set_animation_length(wb_sprite_t* self, const char* name, float length);

// ---- Draw ----

// Rebuilds the sprite-owned mesh at the current time without an OpenGL context.
wb_mesh_t* wb_sprite_render_to_mesh(wb_sprite_t* self);

// Needs a current OpenGL context. Without a texture the sprite is plain white.
void wb_sprite_render_at_point(wb_sprite_t* self, wb_texture_t* texture, wb_point_t lower_left);

// ---- Build in code: layers ----
//
// Only keep a wb_layer_t* while you build that layer. The sprite stores its layers side by
// side, so adding another can move them all and leave the pointer aimed at the old place.
// Use wb_sprite_get_layer to get it again.

// Layers are drawn in the order they are added, whatever their parents.
// Pass NULL for parent_layer_name to create a top-level layer. Returns NULL if the parent
// is missing, if the name is empty, too long or already used, or if memory runs out.
wb_layer_t* wb_sprite_add_layer(wb_sprite_t* self, const char* name, const char* parent_layer_name);
wb_layer_t* wb_sprite_get_layer(wb_sprite_t* self, const char* name);

// Corners 0 and 1 are at the bottom and 2 and 3 are at the top. This gives one its place in
// the layer's shape, and the same place in the image. That is all a square image needs.
void wb_layer_set_vertex(wb_layer_t* self, int corner, float x, float y);
// Gives a corner a different place in the image, and leaves the shape alone. Whatever size the
// image is, it goes from (0, 0) at the lower left to (1, 1).
void wb_layer_set_uv(wb_layer_t* self, int corner, float u, float v);
// Corners move with their own layer's bone, but one can follow another layer's instead. A
// calf whose top corners follow the thigh, for example, stays attached when the knee bends.
//
// Halfway puts the corner between that bone and its own. If the thigh's corners also go
// halfway to the calf, both layers share the bend.
//
// Pass NULL for other_name to go back to the corner's own bone. Returns false if there is no
// layer with either name.
bool wb_sprite_follow(wb_sprite_t* self, const char* layer_name, int corner, const char* other_name,
                      bool halfway);

// Where a layer goes when nothing is playing. Animations move it from there.
typedef struct {
  wb_point_t pivot;    // what it turns around, as a place in its shape
  wb_point_t position; // how far it moves from where its shape is
  float rotation;      // in degrees counterclockwise
} wb_layout_t;

// Starts as all zeros, which leaves the shape where it is inside its parent.
void wb_layer_set_layout(wb_layer_t* self, wb_layout_t layout);

// Stands for a layer that does not have an alpha of its own.
enum { WB_NO_ALPHA = -1 };

// How solid the layer is when nothing is playing, from 0 for invisible to 1. Its children are the
// same, apart from any that have an alpha of their own. A layer starts with WB_NO_ALPHA, which
// gives it its parent's, or 1 if there is no parent.
void wb_layer_set_alpha(wb_layer_t* self, float alpha);

// Where the layer's bone was when the sprite was last drawn, including the sprite's
// scale. Use it to attach other things to the bone. Borrowed until
// another layer is added, or the sprite is reloaded or freed.
const wb_matrix_t* wb_layer_get_matrix(const wb_layer_t* self);

// ---- Build in code: animations ----
//
// An animation moves one layer away from its layout. Its keyframes say how far at certain
// times, one kind of movement at a time. Alpha counts as one too, but it replaces the layer's
// alpha instead of adding to it. Until its first keyframe, a kind of movement changes nothing, and after
// the last it stays there. Animations with the same name in several
// layers play together.

bool wb_sprite_add_animation(wb_sprite_t* self, const char* name, const char* layer_name);

typedef enum {
  WB_KEYFRAME_TYPE_TRANSLATION, // x and y
  WB_KEYFRAME_TYPE_ROTATION,    // z, in degrees counterclockwise
  WB_KEYFRAME_TYPE_PIVOT,       // x and y
  WB_KEYFRAME_TYPE_SCALE,       // x and y, which multiply
  WB_KEYFRAME_TYPE_ALPHA,       // x, from 0 to 1. If several animations have it, the last one added wins
  WB_KEYFRAME_TYPE_Z,           // z, how far to come forward. Saving rounds it to a whole number
  WB_KEYFRAME_TYPE_COUNT
} wb_keyframe_type_t;

// How a movement goes from a keyframe to the next one of its type. https://easings.net draws the first three.
typedef enum {
  WB_EASING_IN_OUT_SINE, // starts and stops slowly
  WB_EASING_IN_SINE,     // starts slowly
  WB_EASING_OUT_SINE,    // stops slowly
  WB_EASING_LINEAR,      // keeps one speed
  WB_EASING_HOLD,        // stays still, and jumps at the next keyframe
  WB_EASING_COUNT
} wb_easing_t;

typedef struct {
  int type;
  float time;
  float x, y, z;
  wb_easing_t easing; // on the way to the next one
} wb_keyframe_t;

// Adds to the animation of one layer. Returns false if that layer has no such animation, or
// if memory runs out.
bool wb_sprite_add_keyframe(wb_sprite_t* self, const char* animation_name, const char* layer_name,
                            wb_keyframe_t keyframe);
// Whether it starts again when it ends, instead of holding its last pose. Like the length,
// this is for every layer that has the animation.
void wb_sprite_set_animation_looping(wb_sprite_t* self, const char* name, bool do_loop);

#endif
