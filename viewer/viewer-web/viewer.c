// viewer-shared/interface.c, exported for view.js to draw.

#include "../viewer-shared/interface.h"
#include <emscripten.h>
#include <stdlib.h>

#define EXPORT EMSCRIPTEN_KEEPALIVE

EXPORT void* new_buffer(int size) { return malloc(size); }
EXPORT int start(const char* json, const void* ttf) { return startInterface(json, ttf, "WebGL"); }
EXPORT void set_skin(const unsigned char* pixels, int width, int height) {
    setSkin((WithBones_Image){pixels, width, height});
}

EXPORT void resize(float width, float height, float pixelsPerPoint) { resizeInterface(width, height, pixelsPerPoint); }
EXPORT void move_pointer(float x, float y) { movePointer(x, y); }
EXPORT void press_pointer(float x, float y) { pressPointer(x, y); }
EXPORT void release_pointer(float x, float y) { releasePointer(x, y); }
EXPORT void forget_pointer(void) { forgetPointer(); }
EXPORT int is_pointer_on_control(void) { return isPointerOnControl(); }
EXPORT void press_key(int key) { pressKey((char)key); }

EXPORT float view_left(void) { return visibleRect().origin.x; }
EXPORT float view_bottom(void) { return visibleRect().origin.y; }
EXPORT float view_width(void) { return visibleRect().size.width; }
EXPORT float view_height(void) { return visibleRect().size.height; }

static Picture pictures[MAX_PICTURES];
EXPORT int next_frame(float delta) {
    advanceInterface(delta);
    return buildPictures(pictures);
}
EXPORT int corner_count(int i) { return WithBones_Sprite_Mesh_vertexCount(pictures[i].mesh); }
EXPORT const float* positions(int i) { return WithBones_Sprite_Mesh_getVertexBuffer(pictures[i].mesh); }
EXPORT const float* coordinates(int i) { return WithBones_Sprite_Mesh_getTexCoordBuffer(pictures[i].mesh); }
EXPORT const float* colours(int i) { return WithBones_Sprite_Mesh_getColourBuffer(pictures[i].mesh); }
EXPORT float offset_x(int i) { return pictures[i].offset.x; }
EXPORT float offset_y(int i) { return pictures[i].offset.y; }
EXPORT int picture_image(int i) { return pictures[i].image; }

EXPORT int image_count(void) { return IMAGE_COUNT; }
EXPORT int image_version(int image) { return imageVersion(image); }
EXPORT const unsigned char* image_pixels(int image) { return imagePixels(image).pixels; }
EXPORT int image_width(int image) { return imagePixels(image).width; }
EXPORT int image_height(int image) { return imagePixels(image).height; }
