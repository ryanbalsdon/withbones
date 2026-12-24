// Everything on screen in both viewers: the title, the scene, the buttons and the
// timeline. A viewer only passes on input and draws the pictures it gets back.
//
// Sizes and positions from the viewer are in points, measured from the top left of
// the window. Pictures are in scene units, with y pointing up.

#ifndef VIEWER_INTERFACE_H
#define VIEWER_INTERFACE_H

#include "scene.h"

// Takes the sprite's JSON, a TrueType font that is borrowed until stop_interface,
// and the name of what draws the pictures. Call set_skin after this.
bool start_interface(const char* json, const void* ttf, const char* renderer);
void stop_interface(void);

// Call this before each frame. It does nothing if the size is the same.
void resize_interface(float width, float height, float pixels_per_point);
// The part of the scene that fills the window.
wb_rect_t visible_rect(void);

// ---- Input, from a mouse or one finger ----

void move_pointer(float x, float y);
void press_pointer(float x, float y);
// A button works if the pointer is still on it when released.
void release_pointer(float x, float y);
// The mouse left the window, or the finger was lifted or taken over by the system.
void forget_pointer(void);
bool is_pointer_on_control(void);
// Capital letters, digits, space, and < or > for the arrow keys.
void press_key(char key);

// ---- Drawing ----

typedef enum {
  IMAGE_NONE,
  IMAGE_SKIN,
  IMAGE_DOT,
  IMAGE_TITLE,
  IMAGE_LABEL,
  IMAGE_CLOCK,
  IMAGE_COUNT
} image_name_t;

typedef struct {
  wb_mesh_t* mesh;
  wb_point_t offset;  // add this to every corner
  image_name_t image; // IMAGE_NONE means plain white
} picture_t;

enum { MAX_PICTURES = 8 };

void advance_interface(float delta);
// Returns how many pictures to draw, in order. They are borrowed until the next call.
int build_pictures(picture_t pictures[MAX_PICTURES]);
// Text images are baked here. Copy them again whenever their version changes. The
// viewer loads the others itself, and their version is always 0.
wb_image_t image_pixels(image_name_t image);
int image_version(image_name_t image);

#endif
