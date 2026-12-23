#include <emscripten.h>
#include "WithBones_Sprite.h"

#define EXPORT EMSCRIPTEN_KEEPALIVE
static WithBones_Sprite* dino;
static WithBones_Sprite_Mesh* mesh;

EXPORT int load_dino(const char* text) {
    if (!dino) dino = WithBones_Sprite_alloc();
    return WithBones_Sprite_load(dino, text) != NULL;
}

EXPORT float select_clip(int index) {
    static const char* names[] = {"Base Layout", "walk", "jump", "run"};
    if (index < 1 || index > 3) return 0;
    WithBones_Sprite_resetAnimationSelection(dino, names[0]);
    WithBones_Sprite_addAnimationSelection(dino, names[index], 0);
    return WithBones_Sprite_getAnimationLength(dino, names[index]);
}

EXPORT int sample(float t) {
    WithBones_Sprite_setTime(dino, t);
    mesh = WithBones_Sprite_renderToMesh(dino);
    return WithBones_Sprite_Mesh_vertexCount(mesh);
}

EXPORT const float* positions(void) { return WithBones_Sprite_Mesh_getVertexBuffer(mesh); }
EXPORT const float* uvs(void) { return WithBones_Sprite_Mesh_getTexCoordBuffer(mesh); }
