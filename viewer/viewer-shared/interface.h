// Everything on screen in both viewers: the title, the scene, the buttons and the
// timeline. A viewer only passes on input and draws the pictures it gets back.
//
// Sizes and positions from the viewer are in points, measured from the top left of
// the window. Pictures are in scene units, with y pointing up.

#ifndef Viewer_interface_h
#define Viewer_interface_h

#include "scene.h"

// Takes the sprite's JSON, a TrueType font that is borrowed until stopInterface,
// and the name of what draws the pictures. Call setSkin after this.
bool startInterface(const char* json, const void* ttf, const char* renderer);
void stopInterface(void);

// Call this before each frame. It does nothing if the size is the same.
void resizeInterface(float width, float height, float pixelsPerPoint);
// The part of the scene that fills the window.
WithBones_Rect visibleRect(void);

// ---- Input, from a mouse or one finger ----

void movePointer(float x, float y);
void pressPointer(float x, float y);
// A button works if the pointer is still on it when released.
void releasePointer(float x, float y);
// The mouse left the window, or the finger was lifted or taken over by the system.
void forgetPointer(void);
bool isPointerOnControl(void);
// Capital letters, digits, space, and < or > for the arrow keys.
void pressKey(char key);

// ---- Drawing ----

typedef enum { IMAGE_NONE, IMAGE_SKIN, IMAGE_DOT, IMAGE_TITLE, IMAGE_LABEL, IMAGE_CLOCK, IMAGE_COUNT } ImageName;

typedef struct {
    WithBones_Sprite_Mesh* mesh;
    WithBones_Point offset;     // add this to every corner
    ImageName image;            // IMAGE_NONE means plain white
} Picture;

enum { MAX_PICTURES = 8 };

void advanceInterface(float delta);
// Returns how many pictures to draw, in order. They are borrowed until the next call.
int buildPictures(Picture pictures[MAX_PICTURES]);
// Text images are baked here. Copy them again whenever their version changes. The
// viewer loads the others itself, and their version is always 0.
WithBones_Image imagePixels(ImageName image);
int imageVersion(ImageName image);

#endif
