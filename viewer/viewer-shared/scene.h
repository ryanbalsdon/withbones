// What both viewers show: a red dinosaur or a clock, and the effects on them.
// Nothing here draws or needs OpenGL. Each viewer does that in its own way.

#ifndef Viewer_scene_h
#define Viewer_scene_h

#include "WithBones_Font.h"
#include "WithBones_ParticleBlaster.h"
#include "WithBones_Sprite.h"

// Scene units, with y pointing up.
#define SCENE_WIDTH 1200
#define SCENE_HEIGHT 810
#define SCENE_GROUND (SCENE_HEIGHT * 0.16f)

enum { CLIP_COUNT = 4 }; // walk, jump, run and clock

// Takes the sprite's JSON and a TrueType font, which is borrowed until freeScene.
bool loadScene(const char* json, const void* ttf);
// The dinosaur's texture, for the effects. The pixels are borrowed until freeScene.
void setSkin(WithBones_Image image);
void freeScene(void);

// Returns the clip's length in seconds, or 0 for the clock because it never ends.
// Choosing the clock also starts the rain.
float selectClip(int index);
const char* clipName(void);
bool isClock(void);

// The dinosaur's pose or the clock's text at a time in the clip. Draw it at
// subjectLowerLeft with subjectImage, but not while its debris is in the air.
WithBones_Sprite_Mesh* subjectAt(float time);
WithBones_Point subjectLowerLeft(void);
WithBones_Image subjectImage(void);
bool isExploding(void);
// Half the width of the shadow on the ground, or 0 for none.
float shadowRadius(void);

// For drawing the clock.
WithBones_Image letterImage(void);
const float* letterColour(void);

void explode(float time);
bool isRaining(void);
void toggleRain(void);
void advanceEffects(float time, float delta);
WithBones_ParticleBlaster* sceneDebris(void);
WithBones_ParticleBlaster* sceneRain(void);

#endif
