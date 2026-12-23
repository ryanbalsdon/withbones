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

#include "WithBones_Collision.h"
#include <math.h>
#include <stddef.h>

// ---- Placement ----

static WithBones_2DGL_Matrix matrixOrIdentity(const WithBones_2DGL_Matrix* placement) {
    return placement ? *placement : WithBones_2DGL_Matrix_Identity();
}

static WithBones_Point placePoint(const WithBones_2DGL_Matrix* placement, WithBones_Point point) {
    WithBones_2DGL_Vertex vertex = WithBones_2DGL_Vertex_XYMake(point.x, point.y);
    WithBones_2DGL_Matrix_transformVertex(placement, &vertex);
    return WithBones_Point_Make(vertex.x, vertex.y);
}

// Directions turn and stretch with the placement, but do not move with it.
static WithBones_Point placeDirection(const WithBones_2DGL_Matrix* placement, WithBones_Point direction) {
    return WithBones_Point_Make(direction.x * placement->m11 + direction.y * placement->m21,
                                direction.x * placement->m12 + direction.y * placement->m22);
}

// The reverse of placeDirection. The placement must not squash everything flat.
static WithBones_Point unplaceDirection(const WithBones_2DGL_Matrix* placement, WithBones_Point direction) {
    float area = placement->m11 * placement->m22 - placement->m12 * placement->m21;
    return WithBones_Point_Make((direction.x * placement->m22 - direction.y * placement->m21) / area,
                                (direction.y * placement->m11 - direction.x * placement->m12) / area);
}

static bool isFlat(const WithBones_2DGL_Matrix* placement) {
    return placement->m11 * placement->m22 == placement->m12 * placement->m21;
}

typedef struct {
    WithBones_Point centre;
    float radius;
} Circle;

static Circle placeParticle(const WithBones_2DGL_Matrix* placement, const WithBones_Particle* particle) {
    float scale = sqrtf(placement->m11 * placement->m11 + placement->m12 * placement->m12);
    return (Circle){placePoint(placement, particle->position), particle->size / 2 * scale};
}

static bool circlesTouch(Circle a, Circle b) {
    float x = a.centre.x - b.centre.x, y = a.centre.y - b.centre.y, reach = a.radius + b.radius;
    return x * x + y * y <= reach * reach;
}

// ---- Bounds, to skip the detailed test for things far apart ----

typedef struct { float left, right, bottom, top; } Bounds;

static const Bounds nothing = {INFINITY, -INFINITY, INFINITY, -INFINITY};

static void growToFit(Bounds* bounds, Circle circle) {
    bounds->left   = fminf(bounds->left,   circle.centre.x - circle.radius);
    bounds->right  = fmaxf(bounds->right,  circle.centre.x + circle.radius);
    bounds->bottom = fminf(bounds->bottom, circle.centre.y - circle.radius);
    bounds->top    = fmaxf(bounds->top,    circle.centre.y + circle.radius);
}

static bool boundsTouch(Bounds a, Bounds b) {
    return a.left <= b.right && b.left <= a.right && a.bottom <= b.top && b.bottom <= a.top;
}

static Bounds boundsOfCircle(Circle circle) {
    Bounds bounds = nothing;
    growToFit(&bounds, circle);
    return bounds;
}

static Bounds boundsOfParticles(WithBones_ParticleBlaster* blaster, const WithBones_2DGL_Matrix* placement) {
    const WithBones_Particle* particles = WithBones_ParticleBlaster_particles(blaster);
    Bounds bounds = nothing;
    for (int i = 0; i < WithBones_ParticleBlaster_particleCount(blaster); ++i)
        growToFit(&bounds, placeParticle(placement, &particles[i]));
    return bounds;
}

// ---- Particles against particles ----

bool WithBones_Collision_betweenParticles(WithBones_Collision* collision,
    WithBones_ParticleBlaster* a, const WithBones_2DGL_Matrix* placementA,
    WithBones_ParticleBlaster* b, const WithBones_2DGL_Matrix* placementB) {
    const WithBones_2DGL_Matrix matrixA = matrixOrIdentity(placementA), matrixB = matrixOrIdentity(placementB);
    const WithBones_Particle* particlesA = WithBones_ParticleBlaster_particles(a);
    const WithBones_Particle* particlesB = WithBones_ParticleBlaster_particles(b);
    const Bounds boundsB = boundsOfParticles(b, &matrixB);

    for (int i = 0; i < WithBones_ParticleBlaster_particleCount(a); ++i) {
        Circle circleA = placeParticle(&matrixA, &particlesA[i]);
        if (!boundsTouch(boundsOfCircle(circleA), boundsB)) continue;
        for (int j = 0; j < WithBones_ParticleBlaster_particleCount(b); ++j) {
            Circle circleB = placeParticle(&matrixB, &particlesB[j]);
            if (!circlesTouch(circleA, circleB)) continue;
            if (collision) {
                collision->point = WithBones_Point_Make((circleA.centre.x + circleB.centre.x) / 2,
                                                        (circleA.centre.y + circleB.centre.y) / 2);
                collision->a = particlesA[i];
                collision->b = particlesB[j];
            }
            return true;
        }
    }
    return false;
}

// Points out of the obstacle, or is zero if the circle does not touch it. The few
// particles a small circle touches say little about the surface, so this looks
// at all those nearby. They lie to one side of a circle at the surface, but
// surround one deep inside, which also gives zero.
static WithBones_Point wayOut(Circle circle, WithBones_ParticleBlaster* obstacle, const WithBones_2DGL_Matrix* placement) {
    const WithBones_Particle* particles = WithBones_ParticleBlaster_particles(obstacle);
    WithBones_Point out = {0, 0};
    float total = 0;
    bool touches = false;
    for (int i = 0; i < WithBones_ParticleBlaster_particleCount(obstacle); ++i) {
        Circle other = placeParticle(placement, &particles[i]);
        float x = circle.centre.x - other.centre.x, y = circle.centre.y - other.centre.y;
        float distance = sqrtf(x * x + y * y);
        if (distance > circle.radius + 6 * other.radius) continue;
        touches = touches || circlesTouch(circle, other);
        out.x += x;
        out.y += y;
        total += distance;
    }
    float length = sqrtf(out.x * out.x + out.y * out.y);
    if (!touches || length <= total * 0.25f) return WithBones_Point_Make(0, 0);
    return WithBones_Point_Make(out.x / length, out.y / length);
}

int WithBones_Collision_bounceOffParticles(
    WithBones_ParticleBlaster* blaster, const WithBones_2DGL_Matrix* placement,
    WithBones_ParticleBlaster* obstacle, const WithBones_2DGL_Matrix* obstaclePlacement,
    WithBones_Collision_Bounce bounce) {
    const WithBones_2DGL_Matrix matrix = matrixOrIdentity(placement), obstacleMatrix = matrixOrIdentity(obstaclePlacement);
    if (isFlat(&matrix)) return 0;
    const Bounds obstacleBounds = boundsOfParticles(obstacle, &obstacleMatrix);
    WithBones_Particle* particles = WithBones_ParticleBlaster_particles(blaster);
    int bounced = 0;

    for (int i = 0; i < WithBones_ParticleBlaster_particleCount(blaster); ++i) {
        WithBones_Particle* particle = &particles[i];
        Circle circle = placeParticle(&matrix, particle);
        if (!boundsTouch(boundsOfCircle(circle), obstacleBounds)) continue;
        WithBones_Point out = wayOut(circle, obstacle, &obstacleMatrix);
        if (out.x == 0 && out.y == 0) continue;
        if (bounce.onlyUp) out = WithBones_Point_Make(0, 1);

        WithBones_Point velocity = placeDirection(&matrix, particle->velocity);
        velocity.x -= bounce.obstacleVelocity.x;
        velocity.y -= bounce.obstacleVelocity.y;
        float leaving = velocity.x * out.x + velocity.y * out.y;
        if (leaving >= 0) continue;

        float push = -(1 + bounce.bounciness) * leaving;
        WithBones_Point change = unplaceDirection(&matrix, WithBones_Point_Make(push * out.x, push * out.y));
        particle->velocity.x += change.x;
        particle->velocity.y += change.y;
        if (bounce.endImmortality) particle->immortal = false;
        ++bounced;
    }
    return bounced;
}

// ---- Stamps of meshes, sprites and textures ----

enum { STAMP_RESOLUTION = 20, FINEST_STAMP = 100 };

static int stampResolution(WithBones_Collision_Bounce bounce) {
    if (bounce.resolution <= 0) return STAMP_RESOLUTION;
    return bounce.resolution < FINEST_STAMP ? bounce.resolution : FINEST_STAMP;
}

// Stamps may be NULL if memory runs out. The caller frees them.
static WithBones_ParticleBlaster* stampMesh(WithBones_Sprite_Mesh* mesh, WithBones_Image image, int resolution) {
    WithBones_ParticleBlaster* stamp = WithBones_ParticleBlaster_alloc(resolution * resolution);
    if (!stamp) return NULL;
    WithBones_ParticleBlaster_addMesh(stamp, mesh, image, WithBones_Point_Make(0, 0),
                                      (WithBones_ParticleBlaster_Burst){.resolution = resolution});
    WithBones_ParticleBlaster_launch(stamp);
    return stamp;
}

static int bounceAndFree(
    WithBones_ParticleBlaster* particles, const WithBones_2DGL_Matrix* placement,
    WithBones_ParticleBlaster* obstacle, const WithBones_2DGL_Matrix* obstaclePlacement,
    WithBones_Collision_Bounce bounce) {
    if (!obstacle) return 0;
    int bounced = WithBones_Collision_bounceOffParticles(particles, placement, obstacle, obstaclePlacement, bounce);
    WithBones_ParticleBlaster_free(obstacle);
    return bounced;
}

int WithBones_Collision_bounceOffMesh(
    WithBones_ParticleBlaster* particles, const WithBones_2DGL_Matrix* placement,
    WithBones_Sprite_Mesh* obstacle, WithBones_Image image, const WithBones_2DGL_Matrix* obstaclePlacement,
    WithBones_Collision_Bounce bounce) {
    return bounceAndFree(particles, placement, stampMesh(obstacle, image, stampResolution(bounce)), obstaclePlacement, bounce);
}

#ifndef WITHBONES_MESH_ONLY

static WithBones_Rect rectOfTexture(WithBones_Texture* texture) {
    WithBones_Size size = WithBones_Texture_size(texture);
    return WithBones_Rect_Make(-size.width / 2, -size.height / 2, size.width, size.height);
}

static Bounds boundsOfRect(WithBones_Rect rect, const WithBones_2DGL_Matrix* placement) {
    const WithBones_2DGL_Matrix matrix = matrixOrIdentity(placement);
    Bounds bounds = nothing;
    for (int i = 0; i < 4; ++i) {
        WithBones_Point corner = {rect.origin.x + i % 2 * rect.size.width, rect.origin.y + i / 2 * rect.size.height};
        growToFit(&bounds, (Circle){placePoint(&matrix, corner), 0});
    }
    return bounds;
}

static Bounds boundsOfSprite(WithBones_Sprite* sprite, const WithBones_2DGL_Matrix* placement) {
    return boundsOfRect(WithBones_Sprite_Mesh_bounds(WithBones_Sprite_renderToMesh(sprite)), placement);
}

static Bounds boundsOfTexture(WithBones_Texture* texture, const WithBones_2DGL_Matrix* placement) {
    return boundsOfRect(rectOfTexture(texture), placement);
}

static WithBones_ParticleBlaster* stampSprite(WithBones_Sprite* sprite, int resolution) {
    WithBones_Image image = WithBones_Texture_getImage(WithBones_Sprite_getTexture(sprite));
    return stampMesh(WithBones_Sprite_renderToMesh(sprite), image, resolution);
}

static WithBones_ParticleBlaster* stampTexture(WithBones_Texture* texture, int resolution) {
    WithBones_ParticleBlaster* stamp = WithBones_ParticleBlaster_alloc(resolution * resolution);
    if (!stamp) return NULL;
    WithBones_ParticleBlaster_addTexture(stamp, texture, rectOfTexture(texture),
                                         (WithBones_ParticleBlaster_Burst){.resolution = resolution});
    WithBones_ParticleBlaster_launch(stamp);
    return stamp;
}

static bool collideAndFree(WithBones_Collision* collision,
    WithBones_ParticleBlaster* a, const WithBones_2DGL_Matrix* placementA,
    WithBones_ParticleBlaster* b, const WithBones_2DGL_Matrix* placementB) {
    bool touching = a && b && WithBones_Collision_betweenParticles(collision, a, placementA, b, placementB);
    WithBones_ParticleBlaster_free(a);
    WithBones_ParticleBlaster_free(b);
    return touching;
}

bool WithBones_Collision_betweenSprites(WithBones_Collision* collision,
    WithBones_Sprite* a, const WithBones_2DGL_Matrix* placementA,
    WithBones_Sprite* b, const WithBones_2DGL_Matrix* placementB) {
    if (!boundsTouch(boundsOfSprite(a, placementA), boundsOfSprite(b, placementB))) return false;
    return collideAndFree(collision, stampSprite(a, STAMP_RESOLUTION), placementA, stampSprite(b, STAMP_RESOLUTION), placementB);
}

bool WithBones_Collision_betweenTextures(WithBones_Collision* collision,
    WithBones_Texture* a, const WithBones_2DGL_Matrix* placementA,
    WithBones_Texture* b, const WithBones_2DGL_Matrix* placementB) {
    if (!boundsTouch(boundsOfTexture(a, placementA), boundsOfTexture(b, placementB))) return false;
    return collideAndFree(collision, stampTexture(a, STAMP_RESOLUTION), placementA, stampTexture(b, STAMP_RESOLUTION), placementB);
}

bool WithBones_Collision_betweenTextureAndSprite(WithBones_Collision* collision,
    WithBones_Texture* a, const WithBones_2DGL_Matrix* placementA,
    WithBones_Sprite* b, const WithBones_2DGL_Matrix* placementB) {
    if (!boundsTouch(boundsOfTexture(a, placementA), boundsOfSprite(b, placementB))) return false;
    return collideAndFree(collision, stampTexture(a, STAMP_RESOLUTION), placementA, stampSprite(b, STAMP_RESOLUTION), placementB);
}

int WithBones_Collision_bounceOffSprite(
    WithBones_ParticleBlaster* particles, const WithBones_2DGL_Matrix* placement,
    WithBones_Sprite* obstacle, const WithBones_2DGL_Matrix* obstaclePlacement,
    WithBones_Collision_Bounce bounce) {
    return bounceAndFree(particles, placement, stampSprite(obstacle, stampResolution(bounce)), obstaclePlacement, bounce);
}

int WithBones_Collision_bounceOffTexture(
    WithBones_ParticleBlaster* particles, const WithBones_2DGL_Matrix* placement,
    WithBones_Texture* obstacle, const WithBones_2DGL_Matrix* obstaclePlacement,
    WithBones_Collision_Bounce bounce) {
    return bounceAndFree(particles, placement, stampTexture(obstacle, stampResolution(bounce)), obstaclePlacement, bounce);
}
#endif
