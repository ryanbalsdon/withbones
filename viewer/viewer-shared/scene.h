// The red dinosaur scene that both viewers show: its layout, clips and effects.
// Nothing here draws or needs OpenGL. Each viewer does that in its own way.

#ifndef Viewer_scene_h
#define Viewer_scene_h

#include "WithBones_ParticleBlaster.h"
#include "WithBones_Sprite.h"

// Scene units, with y pointing up.
#define SCENE_WIDTH 1200
#define SCENE_HEIGHT 810
#define SCENE_GROUND (SCENE_HEIGHT * 0.16f)

enum { CLIP_COUNT = 3 }; // walk, jump and run

// Takes the sprite's JSON.
bool loadScene(const char* json);
// The dinosaur's texture, for the effects. The pixels are borrowed until freeScene.
void setSkin(WithBones_Image image);
void freeScene(void);

// Returns the clip's length in seconds.
float selectClip(int index);
const char* clipName(void);
float clipScale(void);

// The dinosaur's pose at a time in the clip, to be drawn at dinoLowerLeft.
// It is hidden while its debris is in the air.
WithBones_Sprite* dinoAt(float time);
WithBones_Point dinoLowerLeft(void);
bool isExploding(void);

void explode(float time);
void toggleRain(void);
void advanceEffects(float time, float delta);
WithBones_ParticleBlaster* sceneDebris(void);
WithBones_ParticleBlaster* sceneRain(void);

#endif
