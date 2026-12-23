// The scene in viewer-shared/scene.c, exported for view.js to draw.

#include <emscripten.h>
#include <stddef.h>
#include <stdlib.h>
#include "../viewer-shared/scene.h"

#define EXPORT EMSCRIPTEN_KEEPALIVE
static WithBones_Sprite_Mesh* mesh;

EXPORT int load_scene(const char* json, const void* ttf) { return loadScene(json, ttf); }
// Room for the font file, which stays in use while the page is open.
EXPORT void* new_buffer(int size) { return malloc(size); }

// Returns room for the texture's RGBA bytes.
EXPORT unsigned char* new_skin(int width, int height) {
    static unsigned char* pixels;
    free(pixels);
    pixels = malloc((size_t)width * height * 4);
    setSkin((WithBones_Image){pixels, width, height});
    return pixels;
}

// The page numbers its clips from 1. Returns the length, or 0 if it never ends.
EXPORT float select_clip(int number) {
    return number >= 1 && number <= CLIP_COUNT ? selectClip(number - 1) : 0;
}

EXPORT int is_clock(void) { return isClock(); }
EXPORT float shadow_radius(void) { return shadowRadius(); }
EXPORT float subject_left(void) { return subjectLowerLeft().x; }
EXPORT float subject_bottom(void) { return subjectLowerLeft().y; }

EXPORT const unsigned char* letter_pixels(void) { return letterImage().pixels; }
EXPORT int letter_width(void) { return letterImage().width; }
EXPORT int letter_height(void) { return letterImage().height; }
EXPORT const float* letter_colour(void) { return letterColour(); }

// Returns how many vertices to draw: none while the subject is in pieces.
EXPORT int sample(float t) {
    mesh = subjectAt(t);
    return isExploding() ? 0 : WithBones_Sprite_Mesh_vertexCount(mesh);
}

EXPORT const float* positions(void) { return WithBones_Sprite_Mesh_getVertexBuffer(mesh); }
EXPORT const float* uvs(void) { return WithBones_Sprite_Mesh_getTexCoordBuffer(mesh); }

EXPORT void explode_subject(float t) { explode(t); }
EXPORT void toggle_rain(void) { toggleRain(); }
EXPORT int is_raining(void) { return isRaining(); }
EXPORT void advance(float t, float delta) { advanceEffects(t, delta); }

// Effect 0 is the debris and 1 is the rain. Offsets are in bytes.
static WithBones_ParticleBlaster* effect(int index) { return index ? sceneRain() : sceneDebris(); }
EXPORT int particle_count(int index) { return WithBones_ParticleBlaster_particleCount(effect(index)); }
EXPORT const WithBones_Particle* particles(int index) { return WithBones_ParticleBlaster_particles(effect(index)); }
EXPORT int particle_stride(void) { return sizeof(WithBones_Particle); }
EXPORT int particle_position(void) { return offsetof(WithBones_Particle, position); }
EXPORT int particle_colour(void) { return offsetof(WithBones_Particle, colour); }
EXPORT int particle_size(void) { return offsetof(WithBones_Particle, size); }
