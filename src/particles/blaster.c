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

#include <withbones/blaster.h>
#ifndef WB_MESH_ONLY
#include "opengl.h"
#endif
#include "storage.h"
#include <math.h>

// Reading order: cannons are added, launch turns them into particles,
// advanceTime moves those along and renderToMesh draws them.

WB_DEFINE_ARRAY(cannons, wb_cannon_t)

struct wb_blaster {
    wb_blaster_settings_t settings;
    cannons_t cannons;
    float since_launch;
    uint32_t random_state;
    wb_mesh_t* mesh;

    int capacity, count;
    wb_particle_t particles[];
};

wb_blaster_t* wb_blaster_alloc(int capacity) {
    if (capacity <= 0 || capacity > INT_MAX / 24) return NULL;
    wb_blaster_t* self = calloc(1, sizeof(*self) + capacity * sizeof(wb_particle_t));
    if (!self) return NULL;
    self->mesh = wb_mesh_alloc();
    if (!self->mesh) {
        free(self);
        return NULL;
    }
    self->capacity = capacity;
    return wb_blaster_reset(self);
}

wb_blaster_t* wb_blaster_reset(wb_blaster_t* self) {
    self->settings = (wb_blaster_settings_t){
        .life = 1, .size_scale = 1, .floor_bounciness = 0.5f, .floor_roughness = 0.5f, .burst_scatter = 0.25f, .shrink = true
    };
    self->cannons.count = 0;
    self->count = 0;
    self->since_launch = 0;
    self->random_state = 1;
    return self;
}

wb_blaster_t* wb_blaster_free(wb_blaster_t* self) {
    if (!self) return NULL;
    wb_mesh_free(self->mesh);
    free(self->cannons.items);
    free(self);
    return NULL;
}

wb_blaster_settings_t* wb_blaster_settings(wb_blaster_t* self) {
    return &self->settings;
}

// ---- Cannons ----

int wb_blaster_add_cannon(wb_blaster_t* self, wb_cannon_t cannon) {
    if (!cannons_reserve_one(&self->cannons)) return 0;
    self->cannons.items[self->cannons.count++] = cannon;
    return 1;
}

int wb_blaster_add_rain(wb_blaster_t* self, wb_point_t left, wb_point_t right, float speed) {
    return wb_blaster_add_cannon(self, (wb_cannon_t){
        .position = {(left.x + right.x) / 2, (left.y + right.y) / 2},
        .spray_source = {fabsf(right.x - left.x), fabsf(right.y - left.y)},
        .velocity = {0, -speed},
        .colour = {0.2f, 0.3f, 0.9f, 0.8f},
        .size = 5,
        .immortal = true
    });
}

void wb_blaster_remove_cannons(wb_blaster_t* self) {
    self->cannons.count = 0;
}

int wb_blaster_cannon_count(const wb_blaster_t* self) {
    return self->cannons.count;
}

// ---- Stamps ----

typedef struct { int columns, rows; } grid_t;

// Cells are as close to square as the rectangle allows. Zero if there is
// nothing to draw.
static grid_t grid_for(wb_rect_t rect, int resolution) {
    float longer = fmaxf(rect.size.width, rect.size.height);
    if (!(rect.size.width > 0 && rect.size.height > 0) || !isfinite(longer)) return (grid_t){0};
    if (resolution < 1 || resolution > 1024) return (grid_t){0};
    return (grid_t){
        (int)fmaxf(roundf(resolution * rect.size.width / longer), 1),
        (int)fmaxf(roundf(resolution * rect.size.height / longer), 1)
    };
}

// Adds the cannon for one cell, aimed away from the centre of the blast.
static int add_cell(wb_blaster_t* self, wb_rect_t rect, grid_t grid, int column, int row,
                    const float colour[4], wb_burst_t burst) {
    float across = (column + 0.5f) / grid.columns, up = (row + 0.5f) / grid.rows;
    float x = 2 * (across - burst.centre.x), y = 2 * (up - burst.centre.y);
    float speed = burst.speed * (fabsf(x) + fabsf(y));
    return wb_blaster_add_cannon(self, (wb_cannon_t){
        .position = {rect.origin.x + across * rect.size.width, rect.origin.y + up * rect.size.height},
        .velocity = {x * speed, y * speed},
        .scatter = burst.speed * self->settings.burst_scatter,
        .colour = {colour[0], colour[1], colour[2], colour[3]},
        .size = fmaxf(rect.size.width / grid.columns, rect.size.height / grid.rows)
    });
}

static const float faintest = 0.01f;

int wb_blaster_add_image(wb_blaster_t* self, wb_image_t image, wb_rect_t rect, wb_burst_t burst) {
    if (!image.pixels || image.width <= 0 || image.height <= 0) return 0;
    grid_t grid = grid_for(rect, burst.resolution);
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
            if (!add_cell(self, rect, grid, column, row, colour, burst)) {
                self->cannons.count = before;
                return 0;
            }
        }
    }
    return self->cannons.count - before;
}

int wb_blaster_add_mesh(wb_blaster_t* self, wb_mesh_t* mesh, wb_image_t image,
                        wb_point_t lower_left, wb_burst_t burst) {
    // Limbs can swing outside a sprite's unit square, so cover the whole mesh.
    wb_rect_t rect = wb_mesh_bounds(mesh);
    grid_t grid = grid_for(rect, burst.resolution);
    if (!grid.columns) return 0;
    float* picture = malloc((size_t)grid.columns * grid.rows * 4 * sizeof(float));
    if (!picture) return 0;
    wb_mesh_render_rect_to_data(mesh, rect, picture, wb_size(grid.columns, grid.rows), image);
    rect.origin.x += lower_left.x;
    rect.origin.y += lower_left.y;

    int before = self->cannons.count;
    bool added = true;
    for (int column = 0; added && column < grid.columns; ++column) {
        for (int row = 0; added && row < grid.rows; ++row) {
            float* pixel = picture + 4 * ((size_t)column * grid.rows + row);
            float alpha = pixel[3];
            if (alpha < faintest) continue;
            // The picture's colours are multiplied by alpha and ours are not.
            float colour[4] = {pixel[0] / alpha, pixel[1] / alpha, pixel[2] / alpha, alpha};
            added = add_cell(self, rect, grid, column, row, colour, burst);
        }
    }
    free(picture);
    if (!added) self->cannons.count = before;
    return self->cannons.count - before;
}

#ifndef WB_MESH_ONLY
int wb_blaster_add_texture(wb_blaster_t* self, wb_texture_t* texture, wb_rect_t rect, wb_burst_t burst) {
    return wb_blaster_add_image(self, wb_texture_get_image(texture), rect, burst);
}

int wb_blaster_add_sprite(wb_blaster_t* self, wb_sprite_t* sprite, wb_point_t lower_left, wb_burst_t burst) {
    wb_image_t image = wb_texture_get_image(wb_sprite_get_texture(sprite));
    return wb_blaster_add_mesh(self, wb_sprite_render_to_mesh(sprite), image, lower_left, burst);
}
#endif

// ---- Launching ----

// Each blaster has its own xorshift generator, so effects repeat exactly after
// a reset and never disturb the game's random numbers.
static float random_between(wb_blaster_t* self, float low, float high) {
    uint32_t x = self->random_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    self->random_state = x;
    return low + (high - low) * (float)(x >> 8) / (1 << 24);
}

static wb_particle_t fire(wb_blaster_t* self, const wb_cannon_t* cannon) {
    float angle = random_between(self, -0.5f, 0.5f) * cannon->spray_angle;
    float c = cosf(angle), s = sinf(angle);
    wb_point_t velocity = cannon->velocity;
    float kick_angle = random_between(self, 0, 2 * (float)M_PI);
    float kick = random_between(self, 0, cannon->scatter);
    float size = cannon->size * self->settings.size_scale;
    float life = random_between(self, 0.9f, 1.0f) * self->settings.life;

    wb_particle_t particle = {
        .position = {
            cannon->position.x + random_between(self, -0.5f, 0.5f) * cannon->spray_source.width,
            cannon->position.y + random_between(self, -0.5f, 0.5f) * cannon->spray_source.height
        },
        .velocity = {
            velocity.x * c - velocity.y * s + kick * cosf(kick_angle),
            velocity.x * s + velocity.y * c + kick * sinf(kick_angle)
        },
        .size = size, .launch_size = size,
        .life = life, .launch_life = life,
        .immortal = cannon->immortal
    };
    memcpy(particle.colour, cannon->colour, sizeof(particle.colour));
    return particle;
}

int wb_blaster_launch(wb_blaster_t* self) {
    int launched = 0;
    while (launched < self->cannons.count && self->count < self->capacity)
        self->particles[self->count++] = fire(self, &self->cannons.items[launched++]);
    return launched;
}

// ---- Movement ----

// From 1 at launch down to 0.
static float youth(const wb_blaster_t* self, const wb_particle_t* particle) {
    float left = particle->launch_life > 0 ? particle->life / particle->launch_life : 0;
    return self->settings.ease_out ? sinf(left * (float)M_PI / 2) : left;
}

static void bounce_off_floor(wb_blaster_t* self, wb_particle_t* particle) {
    const wb_blaster_settings_t* settings = &self->settings;
    wb_point_t normal = settings->floor_normal;
    float length = sqrtf(normal.x * normal.x + normal.y * normal.y);
    if (length == 0) return;
    normal.x /= length;
    normal.y /= length;

    float height = (particle->position.x - settings->floor_position.x) * normal.x +
                   (particle->position.y - settings->floor_position.y) * normal.y;
    if (height >= 0) return;
    // Averaging two random numbers makes the weakest and strongest bounces rare.
    float roughness = settings->floor_roughness;
    float loss = roughness * (random_between(self, 0, 1) + random_between(self, 0, 1)) / 2;
    float bounciness = settings->floor_bounciness * (1 - loss);

    // Mirror the part of the fall that went through the floor.
    float rebound = 1 + bounciness;
    particle->position.x -= rebound * height * normal.x;
    particle->position.y -= rebound * height * normal.y;

    float climb = particle->velocity.x * normal.x + particle->velocity.y * normal.y;
    if (climb < 0) {
        particle->velocity.x -= rebound * climb * normal.x;
        particle->velocity.y -= rebound * climb * normal.y;
        float sideways = random_between(self, -roughness, roughness) * bounciness * -climb;
        particle->velocity.x += sideways * normal.y;
        particle->velocity.y -= sideways * normal.x;
    }
    particle->immortal = false;
}

static void move_particle(wb_blaster_t* self, wb_particle_t* particle, float delta) {
    // Exact for constant gravity, so the path is the same at any frame rate.
    wb_point_t gravity = particle->immortal ? wb_point(0, 0) : self->settings.gravity;
    particle->position.x += (particle->velocity.x + gravity.x * delta / 2) * delta;
    particle->position.y += (particle->velocity.y + gravity.y * delta / 2) * delta;
    particle->velocity.x += gravity.x * delta;
    particle->velocity.y += gravity.y * delta;

    if (!particle->immortal) particle->life -= delta;
    particle->size = particle->launch_size * (self->settings.shrink ? youth(self, particle) : 1);
    bounce_off_floor(self, particle);
}

// Moves the particles from the given index on, and closes the gaps left by any that die.
static void move_particles(wb_blaster_t* self, int first, float delta) {
    int alive = first;
    for (int i = first; i < self->count; ++i) {
        wb_particle_t particle = self->particles[i];
        move_particle(self, &particle, delta);
        if (particle.life > 0) self->particles[alive++] = particle;
    }
    self->count = alive;
}

void wb_blaster_advance_time(wb_blaster_t* self, float delta) {
    if (!isfinite(delta) || delta <= 0) return;
    move_particles(self, 0, delta);

    float rate = self->settings.launches_per_second;
    if (!isfinite(rate) || rate <= 0) {
        self->since_launch = 0;
        return;
    }
    // Launches due during this step have already been flying for part of it.
    self->since_launch += delta;
    int due = (int)fminf(self->since_launch * rate, 10000);
    for (int later = due - 1; later >= 0; --later) {
        int first = self->count;
        wb_blaster_launch(self);
        move_particles(self, first, self->since_launch - (due - later) / rate);
    }
    self->since_launch = fmaxf(self->since_launch - due / rate, 0);
}

wb_particle_t* wb_blaster_particles(wb_blaster_t* self) {
    return self->particles;
}

int wb_blaster_particle_count(const wb_blaster_t* self) {
    return self->count;
}

// ---- Drawing ----

wb_mesh_t* wb_blaster_render_to_mesh(wb_blaster_t* self) {
    wb_mesh_increase_capacity_to(self->mesh, self->capacity * 6);
    wb_mesh_begin_compiling(self->mesh);
    for (int i = 0; i < self->count; ++i) {
        const wb_particle_t* particle = &self->particles[i];
        float colour[4];
        memcpy(colour, particle->colour, sizeof(colour));
        if (self->settings.fade) colour[3] *= youth(self, particle);
        wb_mesh_add_rect(self->mesh, wb_rect(
            particle->position.x - particle->size / 2, particle->position.y - particle->size / 2,
            particle->size, particle->size), colour);
    }
    wb_mesh_end_compiling(self->mesh);
    return self->mesh;
}

#ifndef WB_MESH_ONLY
void wb_blaster_render(wb_blaster_t* self, wb_texture_t* texture) {
    if (self->count == 0) return;
    wb_mesh_render_with_tex_id(wb_blaster_render_to_mesh(self), wb_texture_get_id(texture));
    // Drawing with a colour array leaves the current colour undefined.
    glColor4f(1, 1, 1, 1);
}
#endif
