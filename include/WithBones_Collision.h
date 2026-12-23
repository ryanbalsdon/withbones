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

#ifndef WithBones_Collision_h
#define WithBones_Collision_h

/*
 WithBones_Collision
 Collision Detection

 Compares what is visible instead of bounding boxes. Sprites and textures are
 stamped into coarse particles first, and each particle collides as a circle.

 A placement is the matrix that was used to draw something. Pass NULL for things
 drawn without one. WithBones_2DGL_Matrix_initWithGLBuffer reads the current
 matrix from OpenGL.
 */

#include "WithBones_2DGL.h"
#include "WithBones_ParticleBlaster.h"

typedef struct {
    WithBones_Point point;  // halfway between the two particles that touch
    WithBones_Particle a;   // copies, before their placement is applied
    WithBones_Particle b;
} WithBones_Collision;

// These return whether anything touches. The collision may be NULL, and is
// only filled in when something does.
bool WithBones_Collision_betweenParticles(WithBones_Collision* collision,
    WithBones_ParticleBlaster* a, const WithBones_2DGL_Matrix* placementA,
    WithBones_ParticleBlaster* b, const WithBones_2DGL_Matrix* placementB);

#ifndef WITHBONES_MESH_ONLY
bool WithBones_Collision_betweenSprites(WithBones_Collision* collision,
    WithBones_Sprite* a, const WithBones_2DGL_Matrix* placementA,
    WithBones_Sprite* b, const WithBones_2DGL_Matrix* placementB);
// Textures are centred on their placement at one unit per pixel, like
// WithBones_Texture_render.
bool WithBones_Collision_betweenTextures(WithBones_Collision* collision,
    WithBones_Texture* a, const WithBones_2DGL_Matrix* placementA,
    WithBones_Texture* b, const WithBones_2DGL_Matrix* placementB);
bool WithBones_Collision_betweenTextureAndSprite(WithBones_Collision* collision,
    WithBones_Texture* a, const WithBones_2DGL_Matrix* placementA,
    WithBones_Sprite* b, const WithBones_2DGL_Matrix* placementB);
#endif

typedef struct {
    float bounciness;               // 0 slides along the obstacle and 1 keeps all the speed
    WithBones_Point obstacleVelocity;
    bool onlyUp;                    // only turn falling particles back up, for a splash
    bool endImmortality;            // let rain start to age once it lands
    // How many pieces the obstacle's longer side is cut into, up to 100. 0 means 20,
    // which suits compact shapes. A line of text needs more, or its strokes are missed.
    int resolution;
} WithBones_Collision_Bounce;

// These turn back particles that are moving into the obstacle. The obstacle is
// never affected. A particle that starts deep inside the obstacle has no surface
// to bounce off and passes through. They return how many particles bounced.
int WithBones_Collision_bounceOffParticles(
    WithBones_ParticleBlaster* particles, const WithBones_2DGL_Matrix* placement,
    WithBones_ParticleBlaster* obstacle, const WithBones_2DGL_Matrix* obstaclePlacement,
    WithBones_Collision_Bounce bounce);
// The mesh is an obstacle such as a sprite's pose, wearing the image as its texture.
int WithBones_Collision_bounceOffMesh(
    WithBones_ParticleBlaster* particles, const WithBones_2DGL_Matrix* placement,
    WithBones_Sprite_Mesh* obstacle, WithBones_Image image, const WithBones_2DGL_Matrix* obstaclePlacement,
    WithBones_Collision_Bounce bounce);
#ifndef WITHBONES_MESH_ONLY
int WithBones_Collision_bounceOffSprite(
    WithBones_ParticleBlaster* particles, const WithBones_2DGL_Matrix* placement,
    WithBones_Sprite* obstacle, const WithBones_2DGL_Matrix* obstaclePlacement,
    WithBones_Collision_Bounce bounce);
int WithBones_Collision_bounceOffTexture(
    WithBones_ParticleBlaster* particles, const WithBones_2DGL_Matrix* placement,
    WithBones_Texture* obstacle, const WithBones_2DGL_Matrix* obstaclePlacement,
    WithBones_Collision_Bounce bounce);
#endif

#endif
