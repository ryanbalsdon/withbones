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

#ifndef WB_COLLISION_H
#define WB_COLLISION_H

/*
 wb_collision
 Collision Detection

 Compares what is visible instead of bounding boxes. Sprites and textures are
 stamped into coarse particles first, and each particle collides as a circle.

 A placement is the matrix that was used to draw something. Pass NULL for things
 drawn without one. wb_matrix_init_with_gl_buffer reads the current
 matrix from OpenGL.
 */

#include <withbones/matrix.h>
#include <withbones/blaster.h>

typedef struct {
  wb_point_t point; // halfway between the two particles that touch
  wb_particle_t a;  // copies, before their placement is applied
  wb_particle_t b;
} wb_collision_t;

// These return whether anything touches. The collision may be NULL, and is
// only filled in when something does.
bool wb_collision_between_particles(wb_collision_t* collision, wb_blaster_t* a,
                                    const wb_matrix_t* placement_a, wb_blaster_t* b,
                                    const wb_matrix_t* placement_b);

#ifndef WB_MESH_ONLY
bool wb_collision_between_sprites(wb_collision_t* collision, wb_sprite_t* a, const wb_matrix_t* placement_a,
                                  wb_sprite_t* b, const wb_matrix_t* placement_b);
// Textures are centred on their placement at one unit per pixel, like
// wb_texture_render.
bool wb_collision_between_textures(wb_collision_t* collision, wb_texture_t* a, const wb_matrix_t* placement_a,
                                   wb_texture_t* b, const wb_matrix_t* placement_b);
bool wb_collision_between_texture_and_sprite(wb_collision_t* collision, wb_texture_t* a,
                                             const wb_matrix_t* placement_a, wb_sprite_t* b,
                                             const wb_matrix_t* placement_b);
#endif

typedef struct {
  float bounciness; // 0 slides along the obstacle and 1 keeps all the speed
  wb_point_t obstacle_velocity;
  bool only_up;         // only turn falling particles back up, for a splash
  bool end_immortality; // let rain start to age once it lands
  // How many pieces the obstacle's longer side is cut into, up to 100. 0 means 20,
  // which suits compact shapes. A line of text needs more, or its strokes are missed.
  int resolution;
} wb_bounce_t;

// These turn back particles that are moving into the obstacle. The obstacle is
// never affected. A particle that starts deep inside the obstacle has no surface
// to bounce off and passes through. They return how many particles bounced.
int wb_collision_bounce_off_particles(wb_blaster_t* particles, const wb_matrix_t* placement,
                                      wb_blaster_t* obstacle, const wb_matrix_t* obstacle_placement,
                                      wb_bounce_t bounce);
// The mesh is an obstacle such as a sprite's pose, wearing the image as its texture.
int wb_collision_bounce_off_mesh(wb_blaster_t* particles, const wb_matrix_t* placement, wb_mesh_t* obstacle,
                                 wb_image_t image, const wb_matrix_t* obstacle_placement, wb_bounce_t bounce);
#ifndef WB_MESH_ONLY
int wb_collision_bounce_off_sprite(wb_blaster_t* particles, const wb_matrix_t* placement,
                                   wb_sprite_t* obstacle, const wb_matrix_t* obstacle_placement,
                                   wb_bounce_t bounce);
int wb_collision_bounce_off_texture(wb_blaster_t* particles, const wb_matrix_t* placement,
                                    wb_texture_t* obstacle, const wb_matrix_t* obstacle_placement,
                                    wb_bounce_t bounce);
#endif

#endif
