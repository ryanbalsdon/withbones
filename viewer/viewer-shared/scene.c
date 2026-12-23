#include "scene.h"
#include "WithBones_Collision.h"

static const struct { const char* name; float scale; } clips[CLIP_COUNT] = {
    {"walk", 560}, {"jump", 380}, {"run", 560},
};

static WithBones_Sprite* dino;
static WithBones_Image skin;
static WithBones_ParticleBlaster* debris;
static WithBones_ParticleBlaster* rain;
static int clip;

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

bool loadScene(const char* json) {
    freeScene();
    dino = WithBones_Sprite_alloc();
    debris = newEffect(5000, 3, 3.5f, 0.7f);
    rain = newEffect(1000, 0.6f, 1.6f, 0.35f);
    if (!debris || !rain || !WithBones_Sprite_load(dino, json)) return false;
    WithBones_ParticleBlaster_addRain(rain, WithBones_Point_Make(0, SCENE_HEIGHT),
                                      WithBones_Point_Make(SCENE_WIDTH, SCENE_HEIGHT), 1000);
    selectClip(0);
    return true;
}

void freeScene(void) {
    dino = WithBones_Sprite_free(dino);
    debris = WithBones_ParticleBlaster_free(debris);
    rain = WithBones_ParticleBlaster_free(rain);
    skin = (WithBones_Image){0};
}

void setSkin(WithBones_Image image) {
    skin = image;
}

float selectClip(int index) {
    clip = index;
    // The base layout puts the bones in place and the clip moves them from there.
    WithBones_Sprite_resetAnimationSelection(dino, "Base Layout");
    WithBones_Sprite_addAnimationSelection(dino, clips[clip].name, 0);
    WithBones_Sprite_setScale(dino, clips[clip].scale);
    return WithBones_Sprite_getAnimationLength(dino, clips[clip].name);
}

const char* clipName(void) { return clips[clip].name; }
float clipScale(void) { return clips[clip].scale; }

WithBones_Sprite* dinoAt(float time) {
    WithBones_Sprite_setTime(dino, time);
    return dino;
}

// The sprite is one unit square with its feet at (0.5, 0.14).
WithBones_Point dinoLowerLeft(void) {
    return WithBones_Point_Make(SCENE_WIDTH / 2 - 0.5f * clipScale(), SCENE_GROUND - 0.14f * clipScale());
}

bool isExploding(void) {
    return WithBones_ParticleBlaster_particleCount(debris) > 0;
}

void explode(float time) {
    if (isExploding()) return;
    const WithBones_ParticleBlaster_Burst burst = {.resolution = 80, .speed = 350, .centre = {0.5f, 0.2f}};
    WithBones_Sprite_Mesh* pose = WithBones_Sprite_renderToMesh(dinoAt(time));
    WithBones_ParticleBlaster_removeCannons(debris);
    WithBones_ParticleBlaster_addMesh(debris, pose, skin, dinoLowerLeft(), burst);
    WithBones_ParticleBlaster_launch(debris);
}

void toggleRain(void) {
    WithBones_ParticleBlaster_Settings* settings = WithBones_ParticleBlaster_settings(rain);
    settings->launchesPerSecond = settings->launchesPerSecond > 0 ? 0 : 300;
}

void advanceEffects(float time, float delta) {
    WithBones_ParticleBlaster_advanceTime(debris, delta);
    WithBones_ParticleBlaster_advanceTime(rain, delta);
    if (isExploding() || WithBones_ParticleBlaster_particleCount(rain) == 0) return;

    WithBones_2DGL_Matrix placement = WithBones_2DGL_Matrix_Identity();
    placement.m41 = dinoLowerLeft().x;
    placement.m42 = dinoLowerLeft().y;
    const WithBones_Collision_Bounce splash = {.bounciness = 0.3f, .endImmortality = true};
    WithBones_Sprite_Mesh* pose = WithBones_Sprite_renderToMesh(dinoAt(time));
    WithBones_Collision_bounceOffMesh(rain, NULL, pose, skin, &placement, splash);
}

WithBones_ParticleBlaster* sceneDebris(void) { return debris; }
WithBones_ParticleBlaster* sceneRain(void) { return rain; }
