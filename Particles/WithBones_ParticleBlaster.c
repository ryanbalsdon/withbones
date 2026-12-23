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

#include "WithBones_ParticleBlaster.h"
#ifndef WITHBONES_MESH_ONLY
#include "OpenGLHelperFunctions.h"
#endif
#include "../internal/WithBones_Storage.h"
#include <math.h>

// Reading order: cannons are added, launch turns them into particles,
// advanceTime moves those along and renderToMesh draws them.

WB_DEFINE_ARRAY(Cannons, WithBones_ParticleCannon)

struct WithBones_ParticleBlaster {
    WithBones_ParticleBlaster_Settings settings;
    Cannons cannons;
    float sinceLaunch;
    uint32_t randomState;
    WithBones_Sprite_Mesh* mesh;

    int capacity, count;
    WithBones_Particle particles[];
};

WithBones_ParticleBlaster* WithBones_ParticleBlaster_alloc(int capacity) {
    if (capacity <= 0 || capacity > INT_MAX / 24) return NULL;
    WithBones_ParticleBlaster* self = calloc(1, sizeof(*self) + capacity * sizeof(WithBones_Particle));
    if (!self) return NULL;
    self->mesh = WithBones_Sprite_Mesh_alloc();
    if (!self->mesh) {
        free(self);
        return NULL;
    }
    self->capacity = capacity;
    return WithBones_ParticleBlaster_reset(self);
}

WithBones_ParticleBlaster* WithBones_ParticleBlaster_reset(WithBones_ParticleBlaster* self) {
    self->settings = (WithBones_ParticleBlaster_Settings){
        .life = 1, .sizeScale = 1, .floorBounciness = 0.5f, .floorRoughness = 0.5f, .burstScatter = 0.25f, .shrink = true
    };
    self->cannons.count = 0;
    self->count = 0;
    self->sinceLaunch = 0;
    self->randomState = 1;
    return self;
}

WithBones_ParticleBlaster* WithBones_ParticleBlaster_free(WithBones_ParticleBlaster* self) {
    if (!self) return NULL;
    WithBones_Sprite_Mesh_free(self->mesh);
    free(self->cannons.items);
    free(self);
    return NULL;
}

WithBones_ParticleBlaster_Settings* WithBones_ParticleBlaster_settings(WithBones_ParticleBlaster* self) {
    return &self->settings;
}

// ---- Cannons ----

int WithBones_ParticleBlaster_addCannon(WithBones_ParticleBlaster* self, WithBones_ParticleCannon cannon) {
    if (!Cannons_reserveOne(&self->cannons)) return 0;
    self->cannons.items[self->cannons.count++] = cannon;
    return 1;
}

int WithBones_ParticleBlaster_addRain(WithBones_ParticleBlaster* self, WithBones_Point left, WithBones_Point right, float speed) {
    return WithBones_ParticleBlaster_addCannon(self, (WithBones_ParticleCannon){
        .position = {(left.x + right.x) / 2, (left.y + right.y) / 2},
        .spraySource = {fabsf(right.x - left.x), fabsf(right.y - left.y)},
        .velocity = {0, -speed},
        .colour = {0.2f, 0.3f, 0.9f, 0.8f},
        .size = 5,
        .immortal = true
    });
}

void WithBones_ParticleBlaster_removeCannons(WithBones_ParticleBlaster* self) {
    self->cannons.count = 0;
}

int WithBones_ParticleBlaster_cannonCount(const WithBones_ParticleBlaster* self) {
    return self->cannons.count;
}

// ---- Stamps ----

typedef struct { int columns, rows; } Grid;

// Cells are as close to square as the rectangle allows. Zero if there is
// nothing to draw.
static Grid gridFor(WithBones_Rect rect, int resolution) {
    float longer = fmaxf(rect.size.width, rect.size.height);
    if (!(rect.size.width > 0 && rect.size.height > 0) || !isfinite(longer)) return (Grid){0};
    if (resolution < 1 || resolution > 1024) return (Grid){0};
    return (Grid){
        (int)fmaxf(roundf(resolution * rect.size.width / longer), 1),
        (int)fmaxf(roundf(resolution * rect.size.height / longer), 1)
    };
}

// Adds the cannon for one cell, aimed away from the centre of the blast.
static int addCell(WithBones_ParticleBlaster* self, WithBones_Rect rect, Grid grid, int column, int row,
                   const float colour[4], WithBones_ParticleBlaster_Burst burst) {
    float across = (column + 0.5f) / grid.columns, up = (row + 0.5f) / grid.rows;
    float x = 2 * (across - burst.centre.x), y = 2 * (up - burst.centre.y);
    float speed = burst.speed * (fabsf(x) + fabsf(y));
    return WithBones_ParticleBlaster_addCannon(self, (WithBones_ParticleCannon){
        .position = {rect.origin.x + across * rect.size.width, rect.origin.y + up * rect.size.height},
        .velocity = {x * speed, y * speed},
        .scatter = burst.speed * self->settings.burstScatter,
        .colour = {colour[0], colour[1], colour[2], colour[3]},
        .size = fmaxf(rect.size.width / grid.columns, rect.size.height / grid.rows)
    });
}

static const float faintest = 0.01f;

int WithBones_ParticleBlaster_addImage(WithBones_ParticleBlaster* self, WithBones_Image image,
                                       WithBones_Rect rect, WithBones_ParticleBlaster_Burst burst) {
    if (!image.pixels || image.width <= 0 || image.height <= 0) return 0;
    Grid grid = gridFor(rect, burst.resolution);
    int before = self->cannons.count;
    for (int column = 0; column < grid.columns; ++column) {
        for (int row = 0; row < grid.rows; ++row) {
            // Use the pixel under the middle of the cell. Images start at the top.
            int x = (int)((column + 0.5f) / grid.columns * image.width);
            int y = image.height - 1 - (int)((row + 0.5f) / grid.rows * image.height);
            const unsigned char* pixel = image.pixels + 4 * ((size_t)y * image.width + x);
            float colour[4];
            for (int i = 0; i < 4; ++i) colour[i] = pixel[i] / 255.0f;
            if (colour[3] < faintest) continue;
            if (!addCell(self, rect, grid, column, row, colour, burst)) {
                self->cannons.count = before;
                return 0;
            }
        }
    }
    return self->cannons.count - before;
}

int WithBones_ParticleBlaster_addMesh(WithBones_ParticleBlaster* self, WithBones_Sprite_Mesh* mesh, WithBones_Image image,
                                      WithBones_Point lowerLeft, WithBones_ParticleBlaster_Burst burst) {
    // Limbs can swing outside a sprite's unit square, so cover the whole mesh.
    WithBones_Rect rect = WithBones_Sprite_Mesh_bounds(mesh);
    Grid grid = gridFor(rect, burst.resolution);
    if (!grid.columns) return 0;
    float* picture = malloc((size_t)grid.columns * grid.rows * 4 * sizeof(float));
    if (!picture) return 0;
    WithBones_Sprite_Mesh_renderRectToData(mesh, rect, picture, WithBones_Size_Make(grid.columns, grid.rows), image);
    rect.origin.x += lowerLeft.x;
    rect.origin.y += lowerLeft.y;

    int before = self->cannons.count;
    bool added = true;
    for (int column = 0; added && column < grid.columns; ++column) {
        for (int row = 0; added && row < grid.rows; ++row) {
            float* pixel = picture + 4 * ((size_t)column * grid.rows + row);
            float alpha = pixel[3];
            if (alpha < faintest) continue;
            // The picture's colours are multiplied by alpha and ours are not.
            float colour[4] = {pixel[0] / alpha, pixel[1] / alpha, pixel[2] / alpha, alpha};
            added = addCell(self, rect, grid, column, row, colour, burst);
        }
    }
    free(picture);
    if (!added) self->cannons.count = before;
    return self->cannons.count - before;
}

#ifndef WITHBONES_MESH_ONLY
int WithBones_ParticleBlaster_addTexture(WithBones_ParticleBlaster* self, WithBones_Texture* texture,
                                         WithBones_Rect rect, WithBones_ParticleBlaster_Burst burst) {
    return WithBones_ParticleBlaster_addImage(self, WithBones_Texture_getImage(texture), rect, burst);
}

int WithBones_ParticleBlaster_addSprite(WithBones_ParticleBlaster* self, WithBones_Sprite* sprite,
                                        WithBones_Point lowerLeft, WithBones_ParticleBlaster_Burst burst) {
    WithBones_Image image = WithBones_Texture_getImage(WithBones_Sprite_getTexture(sprite));
    return WithBones_ParticleBlaster_addMesh(self, WithBones_Sprite_renderToMesh(sprite), image, lowerLeft, burst);
}
#endif

// ---- Launching ----

// Each blaster has its own xorshift generator, so effects repeat exactly after
// a reset and never disturb the game's random numbers.
static float randomBetween(WithBones_ParticleBlaster* self, float low, float high) {
    uint32_t x = self->randomState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    self->randomState = x;
    return low + (high - low) * (float)(x >> 8) / (1 << 24);
}

static WithBones_Particle fire(WithBones_ParticleBlaster* self, const WithBones_ParticleCannon* cannon) {
    float angle = randomBetween(self, -0.5f, 0.5f) * cannon->sprayAngle;
    float c = cosf(angle), s = sinf(angle);
    WithBones_Point velocity = cannon->velocity;
    float kickAngle = randomBetween(self, 0, 2 * (float)M_PI);
    float kick = randomBetween(self, 0, cannon->scatter);
    float size = cannon->size * self->settings.sizeScale;
    float life = randomBetween(self, 0.9f, 1.0f) * self->settings.life;

    WithBones_Particle particle = {
        .position = {
            cannon->position.x + randomBetween(self, -0.5f, 0.5f) * cannon->spraySource.width,
            cannon->position.y + randomBetween(self, -0.5f, 0.5f) * cannon->spraySource.height
        },
        .velocity = {
            velocity.x * c - velocity.y * s + kick * cosf(kickAngle),
            velocity.x * s + velocity.y * c + kick * sinf(kickAngle)
        },
        .size = size, .launchSize = size,
        .life = life, .launchLife = life,
        .immortal = cannon->immortal
    };
    memcpy(particle.colour, cannon->colour, sizeof(particle.colour));
    return particle;
}

int WithBones_ParticleBlaster_launch(WithBones_ParticleBlaster* self) {
    int launched = 0;
    while (launched < self->cannons.count && self->count < self->capacity)
        self->particles[self->count++] = fire(self, &self->cannons.items[launched++]);
    return launched;
}

// ---- Movement ----

// From 1 at launch down to 0.
static float youth(const WithBones_ParticleBlaster* self, const WithBones_Particle* particle) {
    float left = particle->launchLife > 0 ? particle->life / particle->launchLife : 0;
    return self->settings.easeOut ? sinf(left * (float)M_PI / 2) : left;
}

static void bounceOffFloor(WithBones_ParticleBlaster* self, WithBones_Particle* particle) {
    const WithBones_ParticleBlaster_Settings* settings = &self->settings;
    WithBones_Point normal = settings->floorNormal;
    float length = sqrtf(normal.x * normal.x + normal.y * normal.y);
    if (length == 0) return;
    normal.x /= length;
    normal.y /= length;

    float height = (particle->position.x - settings->floorPosition.x) * normal.x +
                   (particle->position.y - settings->floorPosition.y) * normal.y;
    if (height >= 0) return;
    // Averaging two random numbers makes the weakest and strongest bounces rare.
    float roughness = settings->floorRoughness;
    float loss = roughness * (randomBetween(self, 0, 1) + randomBetween(self, 0, 1)) / 2;
    float bounciness = settings->floorBounciness * (1 - loss);

    // Mirror the part of the fall that went through the floor.
    float rebound = 1 + bounciness;
    particle->position.x -= rebound * height * normal.x;
    particle->position.y -= rebound * height * normal.y;

    float climb = particle->velocity.x * normal.x + particle->velocity.y * normal.y;
    if (climb < 0) {
        particle->velocity.x -= rebound * climb * normal.x;
        particle->velocity.y -= rebound * climb * normal.y;
        float sideways = randomBetween(self, -roughness, roughness) * bounciness * -climb;
        particle->velocity.x += sideways * normal.y;
        particle->velocity.y -= sideways * normal.x;
    }
    particle->immortal = false;
}

static void moveParticle(WithBones_ParticleBlaster* self, WithBones_Particle* particle, float delta) {
    // Exact for constant gravity, so the path is the same at any frame rate.
    WithBones_Point gravity = particle->immortal ? WithBones_Point_Make(0, 0) : self->settings.gravity;
    particle->position.x += (particle->velocity.x + gravity.x * delta / 2) * delta;
    particle->position.y += (particle->velocity.y + gravity.y * delta / 2) * delta;
    particle->velocity.x += gravity.x * delta;
    particle->velocity.y += gravity.y * delta;

    if (!particle->immortal) particle->life -= delta;
    particle->size = particle->launchSize * (self->settings.shrink ? youth(self, particle) : 1);
    bounceOffFloor(self, particle);
}

// Moves the particles from the given index on, and closes the gaps left by any that die.
static void moveParticles(WithBones_ParticleBlaster* self, int first, float delta) {
    int alive = first;
    for (int i = first; i < self->count; ++i) {
        WithBones_Particle particle = self->particles[i];
        moveParticle(self, &particle, delta);
        if (particle.life > 0) self->particles[alive++] = particle;
    }
    self->count = alive;
}

void WithBones_ParticleBlaster_advanceTime(WithBones_ParticleBlaster* self, float delta) {
    if (!isfinite(delta) || delta <= 0) return;
    moveParticles(self, 0, delta);

    float rate = self->settings.launchesPerSecond;
    if (!isfinite(rate) || rate <= 0) {
        self->sinceLaunch = 0;
        return;
    }
    // Launches due during this step have already been flying for part of it.
    self->sinceLaunch += delta;
    int due = (int)fminf(self->sinceLaunch * rate, 10000);
    for (int later = due - 1; later >= 0; --later) {
        int first = self->count;
        WithBones_ParticleBlaster_launch(self);
        moveParticles(self, first, self->sinceLaunch - (due - later) / rate);
    }
    self->sinceLaunch = fmaxf(self->sinceLaunch - due / rate, 0);
}

WithBones_Particle* WithBones_ParticleBlaster_particles(WithBones_ParticleBlaster* self) {
    return self->particles;
}

int WithBones_ParticleBlaster_particleCount(const WithBones_ParticleBlaster* self) {
    return self->count;
}

// ---- Drawing ----

WithBones_Sprite_Mesh* WithBones_ParticleBlaster_renderToMesh(WithBones_ParticleBlaster* self) {
    WithBones_Sprite_Mesh_increaseCapacityTo(self->mesh, self->capacity * 6);
    WithBones_Sprite_Mesh_beginCompiling(self->mesh);
    for (int i = 0; i < self->count; ++i) {
        const WithBones_Particle* particle = &self->particles[i];
        float colour[4];
        memcpy(colour, particle->colour, sizeof(colour));
        if (self->settings.fade) colour[3] *= youth(self, particle);
        WithBones_Sprite_Mesh_addRect(self->mesh, WithBones_Rect_Make(
            particle->position.x - particle->size / 2, particle->position.y - particle->size / 2,
            particle->size, particle->size), colour);
    }
    WithBones_Sprite_Mesh_endCompiling(self->mesh);
    return self->mesh;
}

#ifndef WITHBONES_MESH_ONLY
void WithBones_ParticleBlaster_render(WithBones_ParticleBlaster* self, WithBones_Texture* texture) {
    if (self->count == 0) return;
    WithBones_Sprite_Mesh_renderWithTexID(WithBones_ParticleBlaster_renderToMesh(self), WithBones_Texture_getID(texture));
    // Drawing with a colour array leaves the current colour undefined.
    glColor4f(1, 1, 1, 1);
}
#endif
