#include "scene.h"
#include "WithBones_Collision.h"
#include <stdio.h>

static const struct { const char* name; float scale; } clips[CLIP_COUNT] = {
    {"walk", 560}, {"jump", 380}, {"run", 560}, {"clock", 0},
};
enum { CLOCK = CLIP_COUNT - 1 };

static const float textHeight = 250;
static const float cream[4] = {1, 0.9f, 0.72f, 1};
static unsigned char fontMemory[3 << 20];
static WithBones_Font* font;
static WithBones_Sprite_Mesh* text;

static WithBones_Sprite* dino;
static WithBones_Image skin;
static WithBones_ParticleBlaster* debris;
static WithBones_ParticleBlaster* rain;
static int clip;
static bool clockExploded;

static WithBones_ParticleBlaster* newEffect(int capacity, float life, float sizeScale, float bounciness) {
    WithBones_ParticleBlaster* effect = WithBones_ParticleBlaster_alloc(capacity);
    if (!effect) return NULL;
    WithBones_ParticleBlaster_Settings* settings = WithBones_ParticleBlaster_settings(effect);
    settings->life = life;
    settings->sizeScale = sizeScale;
    settings->gravity.y = -900;
    settings->floorPosition.y = SCENE_GROUND;
    settings->floorNormal.y = 1;
    settings->floorBounciness = bounciness;
    settings->floorRoughness = 0.9f;
    settings->easeOut = true;
    return effect;
}

bool loadScene(const char* json, const void* ttf) {
    freeScene();
    font = WithBones_Font_bake(fontMemory, sizeof(fontMemory), ttf, textHeight, "0123456789:.");
    text = WithBones_Sprite_Mesh_alloc();
    dino = WithBones_Sprite_alloc();
    debris = newEffect(5000, 3, 3.5f, 0.7f);
    rain = newEffect(1000, 0.6f, 1.6f, 0.35f);
    if (!font || !text || !debris || !rain || !WithBones_Sprite_load(dino, json)) return false;
    WithBones_ParticleBlaster_addRain(rain, WithBones_Point_Make(0, SCENE_HEIGHT),
                                      WithBones_Point_Make(SCENE_WIDTH, SCENE_HEIGHT), 1000);
    selectClip(0);
    return true;
}

void freeScene(void) {
    font = NULL;
    if (text) text = WithBones_Sprite_Mesh_free(text);
    if (dino) dino = WithBones_Sprite_free(dino);
    debris = WithBones_ParticleBlaster_free(debris);
    rain = WithBones_ParticleBlaster_free(rain);
    skin = (WithBones_Image){0};
}

void setSkin(WithBones_Image image) {
    skin = image;
}

float selectClip(int index) {
    clip = index;
    if (isClock()) {
        if (!isRaining()) toggleRain();
        return 0;
    }
    // The base layout puts the bones in place and the clip moves them from there.
    WithBones_Sprite_resetAnimationSelection(dino, "Base Layout");
    WithBones_Sprite_addAnimationSelection(dino, clips[clip].name, 0);
    WithBones_Sprite_setScale(dino, clips[clip].scale);
    return WithBones_Sprite_getAnimationLength(dino, clips[clip].name);
}

const char* clipName(void) { return clips[clip].name; }
bool isClock(void) { return clip == CLOCK; }

// Minutes, seconds and hundredths, rebuilt from nothing every frame.
static WithBones_Sprite_Mesh* clockAt(float time) {
    int hundredths = (int)(time * 100);
    char digits[32];
    snprintf(digits, sizeof(digits), "%d:%02d.%02d", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);

    // Letters differ in width, so centre each in a slot to keep the text still.
    const float wide = WithBones_Font_textWidth(font, "0", textHeight), narrow = wide * 0.45f;
    float width = 0;
    for (const char* c = digits; *c; ++c) width += *c >= '0' && *c <= '9' ? wide : narrow;

    WithBones_Point pen = {-width / 2, 0};
    WithBones_Sprite_Mesh_beginCompiling(text);
    for (const char* c = digits; *c; ++c) {
        const char letter[] = {*c, 0};
        float slot = *c >= '0' && *c <= '9' ? wide : narrow;
        float margin = (slot - WithBones_Font_textWidth(font, letter, textHeight)) / 2;
        WithBones_Font_addText(font, text, letter, textHeight, WithBones_Point_Make(pen.x + margin, pen.y), cream, NULL);
        pen.x += slot;
    }
    WithBones_Sprite_Mesh_endCompiling(text);
    return text;
}

WithBones_Sprite_Mesh* subjectAt(float time) {
    if (isClock()) return clockAt(time);
    WithBones_Sprite_setTime(dino, time);
    return WithBones_Sprite_renderToMesh(dino);
}

// The sprite is one unit square with its feet at (0.5, 0.14). The clock is
// centred on its own origin and hangs in the air.
WithBones_Point subjectLowerLeft(void) {
    if (isClock()) return WithBones_Point_Make(SCENE_WIDTH / 2, SCENE_HEIGHT * 0.42f);
    float scale = clips[clip].scale;
    return WithBones_Point_Make(SCENE_WIDTH / 2 - 0.5f * scale, SCENE_GROUND - 0.14f * scale);
}

WithBones_Image subjectImage(void) { return isClock() ? letterImage() : skin; }
float shadowRadius(void) { return isClock() ? 0 : clips[clip].scale * 0.36f; }
WithBones_Image letterImage(void) { return WithBones_Font_getImage(font); }
const float* letterColour(void) { return cream; }

// Debris left over from the other scene does not hide this one.
bool isExploding(void) {
    return clockExploded == isClock() && WithBones_ParticleBlaster_particleCount(debris) > 0;
}

void explode(float time) {
    if (isExploding()) return;
    clockExploded = isClock();
    const WithBones_ParticleBlaster_Burst burst = {.resolution = isClock() ? 110 : 80, .speed = 350, .centre = {0.5f, 0.2f}};
    WithBones_ParticleBlaster_removeCannons(debris);
    WithBones_ParticleBlaster_addMesh(debris, subjectAt(time), subjectImage(), subjectLowerLeft(), burst);
    WithBones_ParticleBlaster_launch(debris);
}

bool isRaining(void) {
    return WithBones_ParticleBlaster_settings(rain)->launchesPerSecond > 0;
}

void toggleRain(void) {
    WithBones_ParticleBlaster_settings(rain)->launchesPerSecond = isRaining() ? 0 : 300;
}

void advanceEffects(float time, float delta) {
    WithBones_ParticleBlaster_advanceTime(debris, delta);
    WithBones_ParticleBlaster_advanceTime(rain, delta);
    if (isExploding() || WithBones_ParticleBlaster_particleCount(rain) == 0) return;

    WithBones_2DGL_Matrix placement = WithBones_2DGL_Matrix_Identity();
    placement.m41 = subjectLowerLeft().x;
    placement.m42 = subjectLowerLeft().y;
    const WithBones_Collision_Bounce splash = {
        .bounciness = 0.3f, .endImmortality = true, .resolution = isClock() ? 80 : 20
    };
    WithBones_Collision_bounceOffMesh(rain, NULL, subjectAt(time), subjectImage(), &placement, splash);
}

WithBones_ParticleBlaster* sceneDebris(void) { return debris; }
WithBones_ParticleBlaster* sceneRain(void) { return rain; }
