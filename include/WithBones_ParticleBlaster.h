/*
 *    Copyright 2012 Ryan Balsdon
 *
 *    This file is part of the WithBones libraries.
 *
 *    WithBones is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation, either version 3 of the License, or
 *    (at your option) any later version.
 *
 *    WithBones is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with WithBones.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef WithBones_ParticleBlaster_h
#define WithBones_ParticleBlaster_h

/*
 WithBones_ParticleBlaster
 Particle Effects

 A blaster owns a set of cannons and the particles they fire. A stamp turns a
 picture or a posed sprite into one cannon per visible pixel, so launching it
 blows the picture apart in its own colours.

 Distances are in the caller's units, y points up and times are in seconds.
 Colours have separate alpha.
 */

#include "ObjCTypes.h"
#include "WithBones_Sprite.h"

typedef struct {
    WithBones_Point position;
    WithBones_Point velocity;
    float colour[4];
    float size;         // current width
    float life;         // time left
    float launchSize;
    float launchLife;
    bool immortal;      // ignores age and gravity until its first bounce
} WithBones_Particle;

typedef struct {
    WithBones_Point position;
    WithBones_Point velocity;
    float colour[4];
    float size;
    float sprayAngle;           // width of the cone of fire, in radians
    WithBones_Size spraySource; // particles start anywhere in this box around the position
    float scatter;              // speed of an extra kick in a random direction, at most
    bool immortal;
} WithBones_ParticleCannon;

// Change these at any time. Particles take their life and size at launch.
typedef struct {
    float life;                 // each particle lasts between 90% and 100% of this
    float sizeScale;            // round textures look best a little above 1
    float launchesPerSecond;    // 0 fires only when launch is called
    WithBones_Point gravity;    // acceleration

    WithBones_Point floorPosition;  // any point on the floor
    WithBones_Point floorNormal;    // points away from the floor. (0, 0) means no floor
    float floorBounciness;          // 0 slides along the floor and 1 keeps all its speed
    // From 0 to 1. A rough floor weakens each bounce by a random amount and sends
    // it off to one side, so particles do not all peak in a line. 0 is smooth.
    float floorRoughness;

    // Kicks each particle of a stamp in a random direction, by up to this fraction
    // of the burst's speed. It hides the grid in organic shapes. Set it to 0 to
    // keep the pieces in line, for things like buildings. Used when stamping.
    float burstScatter;

    bool shrink;    // particles shrink away as they age
    bool fade;      // particles turn transparent as they age
    bool easeOut;   // shrink and fade slowly at first instead of evenly
} WithBones_ParticleBlaster_Settings;

// How to blow up a stamp.
typedef struct {
    int resolution;         // particles along the longer side, up to 1024
    float speed;            // for a particle one half-width from the centre. Further ones are faster
    WithBones_Point centre; // of the blast, from (0, 0) at the lower left to (1, 1)
} WithBones_ParticleBlaster_Burst;

typedef struct WithBones_ParticleBlaster WithBones_ParticleBlaster;

// The capacity is the most particles alive at once. Nothing launches while full.
// Only adding cannons and drawing for the first time allocate more memory.
WithBones_ParticleBlaster* WithBones_ParticleBlaster_alloc(int capacity);
WithBones_ParticleBlaster* WithBones_ParticleBlaster_reset(WithBones_ParticleBlaster* self);
WithBones_ParticleBlaster* WithBones_ParticleBlaster_free(WithBones_ParticleBlaster* self);

WithBones_ParticleBlaster_Settings* WithBones_ParticleBlaster_settings(WithBones_ParticleBlaster* self);

// These return how many cannons they added, or 0 on failure.
int WithBones_ParticleBlaster_addCannon(WithBones_ParticleBlaster* self, WithBones_ParticleCannon cannon);
// Drops fall at a steady speed from the line between two points. Age and gravity
// only affect them once they land.
int WithBones_ParticleBlaster_addRain(WithBones_ParticleBlaster* self, WithBones_Point left, WithBones_Point right, float speed);
// The rectangle is where the image is drawn.
int WithBones_ParticleBlaster_addImage(WithBones_ParticleBlaster* self, WithBones_Image image,
                                       WithBones_Rect rect, WithBones_ParticleBlaster_Burst burst);
// Stamps a mesh such as a sprite's pose, wearing the image as its texture.
int WithBones_ParticleBlaster_addMesh(WithBones_ParticleBlaster* self, WithBones_Sprite_Mesh* mesh, WithBones_Image image,
                                      WithBones_Point lowerLeft, WithBones_ParticleBlaster_Burst burst);
#ifndef WITHBONES_MESH_ONLY
int WithBones_ParticleBlaster_addTexture(WithBones_ParticleBlaster* self, WithBones_Texture* texture,
                                         WithBones_Rect rect, WithBones_ParticleBlaster_Burst burst);
// Stamps the current pose where WithBones_Sprite_renderAtPoint would draw it.
int WithBones_ParticleBlaster_addSprite(WithBones_ParticleBlaster* self, WithBones_Sprite* sprite,
                                        WithBones_Point lowerLeft, WithBones_ParticleBlaster_Burst burst);
#endif
// Leaves particles in flight. Use this before stamping a sprite's new pose.
void WithBones_ParticleBlaster_removeCannons(WithBones_ParticleBlaster* self);
int WithBones_ParticleBlaster_cannonCount(const WithBones_ParticleBlaster* self);

// Fires every cannon once. Returns how many particles there was room for.
int WithBones_ParticleBlaster_launch(WithBones_ParticleBlaster* self);
void WithBones_ParticleBlaster_advanceTime(WithBones_ParticleBlaster* self, float delta);

// Borrowed until the next launch, advance, reset or free. You may change them.
WithBones_Particle* WithBones_ParticleBlaster_particles(WithBones_ParticleBlaster* self);
int WithBones_ParticleBlaster_particleCount(const WithBones_ParticleBlaster* self);

// Rebuilds the blaster-owned mesh, with one square per particle.
WithBones_Sprite_Mesh* WithBones_ParticleBlaster_renderToMesh(WithBones_ParticleBlaster* self);
#ifndef WITHBONES_MESH_ONLY
// Needs the same OpenGL state as WithBones_Sprite_render. Without a texture the
// particles are plain squares.
void WithBones_ParticleBlaster_render(WithBones_ParticleBlaster* self, WithBones_Texture* texture);
#endif

#endif
