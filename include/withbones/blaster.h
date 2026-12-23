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

#ifndef WB_BLASTER_H
#define WB_BLASTER_H

/*
 wb_blaster
 Particle Effects

 A blaster owns a set of cannons and the particles they fire. A stamp turns a
 picture or a posed sprite into one cannon per visible pixel, so launching it
 blows the picture apart in its own colours.

 Distances are in the caller's units, y points up and times are in seconds.
 Colours have separate alpha.
 */

#include <withbones/types.h>
#include <withbones/sprite.h>

typedef struct {
    wb_point_t position;
    wb_point_t velocity;
    float colour[4];
    float size;         // current width
    float life;         // time left
    float launch_size;
    float launch_life;
    bool immortal;      // ignores age and gravity until its first bounce
} wb_particle_t;

typedef struct {
    wb_point_t position;
    wb_point_t velocity;
    float colour[4];
    float size;
    float spray_angle;      // width of the cone of fire, in radians
    wb_size_t spray_source; // particles start anywhere in this box around the position
    float scatter;          // speed of an extra kick in a random direction, at most
    bool immortal;
} wb_cannon_t;

// Change these at any time. Particles take their life and size at launch.
typedef struct {
    float life;                 // each particle lasts between 90% and 100% of this
    float size_scale;           // round textures look best a little above 1
    float launches_per_second;  // 0 fires only when launch is called
    wb_point_t gravity;         // acceleration

    wb_point_t floor_position;  // any point on the floor
    wb_point_t floor_normal;    // points away from the floor. (0, 0) means no floor
    float floor_bounciness;     // 0 slides along the floor and 1 keeps all its speed
    // From 0 to 1. A rough floor weakens each bounce by a random amount and sends
    // it off to one side, so particles do not all peak in a line. 0 is smooth.
    float floor_roughness;

    // Kicks each particle of a stamp in a random direction, by up to this fraction
    // of the burst's speed. It hides the grid in organic shapes. Set it to 0 to
    // keep the pieces in line, for things like buildings. Used when stamping.
    float burst_scatter;

    bool shrink;    // particles shrink away as they age
    bool fade;      // particles turn transparent as they age
    bool ease_out;  // shrink and fade slowly at first instead of evenly
} wb_blaster_settings_t;

// How to blow up a stamp.
typedef struct {
    int resolution;     // particles along the longer side, up to 1024
    float speed;        // for a particle one half-width from the centre. Further ones are faster
    wb_point_t centre;  // of the blast, from (0, 0) at the lower left to (1, 1)
} wb_burst_t;

typedef struct wb_blaster wb_blaster_t;

// The capacity is the most particles alive at once. Nothing launches while full.
// Only adding cannons and drawing for the first time allocate more memory.
wb_blaster_t* wb_blaster_alloc(int capacity);
wb_blaster_t* wb_blaster_reset(wb_blaster_t* self);
wb_blaster_t* wb_blaster_free(wb_blaster_t* self);

wb_blaster_settings_t* wb_blaster_settings(wb_blaster_t* self);

// These return how many cannons they added, or 0 on failure.
int wb_blaster_add_cannon(wb_blaster_t* self, wb_cannon_t cannon);
// Drops fall at a steady speed from the line between two points. Age and gravity
// only affect them once they land.
int wb_blaster_add_rain(wb_blaster_t* self, wb_point_t left, wb_point_t right, float speed);
// The rectangle is where the image is drawn.
int wb_blaster_add_image(wb_blaster_t* self, wb_image_t image, wb_rect_t rect, wb_burst_t burst);
// Stamps a mesh such as a sprite's pose, wearing the image as its texture.
int wb_blaster_add_mesh(wb_blaster_t* self, wb_mesh_t* mesh, wb_image_t image,
                        wb_point_t lower_left, wb_burst_t burst);
#ifndef WB_MESH_ONLY
int wb_blaster_add_texture(wb_blaster_t* self, wb_texture_t* texture, wb_rect_t rect, wb_burst_t burst);
// Stamps the current pose where wb_sprite_render_at_point would draw it.
int wb_blaster_add_sprite(wb_blaster_t* self, wb_sprite_t* sprite, wb_point_t lower_left, wb_burst_t burst);
#endif
// Leaves particles in flight. Use this before stamping a sprite's new pose.
void wb_blaster_remove_cannons(wb_blaster_t* self);
int wb_blaster_cannon_count(const wb_blaster_t* self);

// Fires every cannon once. Returns how many particles there was room for.
int wb_blaster_launch(wb_blaster_t* self);
void wb_blaster_advance_time(wb_blaster_t* self, float delta);

// Borrowed until the next launch, advance, reset or free. You may change them.
wb_particle_t* wb_blaster_particles(wb_blaster_t* self);
int wb_blaster_particle_count(const wb_blaster_t* self);

// Rebuilds the blaster-owned mesh, with one square per particle.
wb_mesh_t* wb_blaster_render_to_mesh(wb_blaster_t* self);
#ifndef WB_MESH_ONLY
// Needs the same OpenGL state as wb_sprite_render. Without a texture the
// particles are plain squares.
void wb_blaster_render(wb_blaster_t* self, wb_texture_t* texture);
#endif

#endif
