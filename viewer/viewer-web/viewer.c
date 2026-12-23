// The scene in viewer-shared/scene.c, exported for view.js to draw.

#include <emscripten.h>
#include <stddef.h>
#include <stdlib.h>
#include "../viewer-shared/scene.h"

#define EXPORT EMSCRIPTEN_KEEPALIVE
static WithBones_Sprite_Mesh* mesh;

EXPORT int load_dino(const char* text) { return loadScene(text); }

// Returns room for the texture's RGBA bytes.
EXPORT unsigned char* new_skin(int width, int height) {
    static unsigned char* pixels;
    free(pixels);
    pixels = malloc((size_t)width * height * 4);
    setSkin((WithBones_Image){pixels, width, height});
    return pixels;
}

// The page numbers its clips from 1. Returns the length, or 0 if there is none.
EXPORT float select_clip(int number) {
    return number >= 1 && number <= CLIP_COUNT ? selectClip(number - 1) : 0;
}

EXPORT float clip_scale(void) { return clipScale(); }
EXPORT float dino_left(void) { return dinoLowerLeft().x; }
EXPORT float dino_bottom(void) { return dinoLowerLeft().y; }

// Returns how many vertices to draw: none while the dinosaur is in pieces.
EXPORT int sample(float t) {
    mesh = WithBones_Sprite_renderToMesh(dinoAt(t));
    return isExploding() ? 0 : WithBones_Sprite_Mesh_vertexCount(mesh);
}

EXPORT const float* positions(void) { return WithBones_Sprite_Mesh_getVertexBuffer(mesh); }
EXPORT const float* uvs(void) { return WithBones_Sprite_Mesh_getTexCoordBuffer(mesh); }

EXPORT void explode_dino(float t) { explode(t); }
EXPORT void toggle_rain(void) { toggleRain(); }
EXPORT void advance(float t, float delta) { advanceEffects(t, delta); }

// Effect 0 is the debris and 1 is the rain. Offsets are in bytes.
static WithBones_ParticleBlaster* effect(int index) { return index ? sceneRain() : sceneDebris(); }
EXPORT int particle_count(int index) { return WithBones_ParticleBlaster_particleCount(effect(index)); }
EXPORT const WithBones_Particle* particles(int index) { return WithBones_ParticleBlaster_particles(effect(index)); }
EXPORT int particle_stride(void) { return sizeof(WithBones_Particle); }
EXPORT int particle_position(void) { return offsetof(WithBones_Particle, position); }
EXPORT int particle_colour(void) { return offsetof(WithBones_Particle, colour); }
EXPORT int particle_size(void) { return offsetof(WithBones_Particle, size); }
