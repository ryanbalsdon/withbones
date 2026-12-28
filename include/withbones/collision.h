// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_COLLISION_H
#define WB_COLLISION_H

/*
 wb_collision
 Collision Detection

 Compares what is visible instead of bounding boxes. Sprites and textures are
 stamped into coarse particles first, and each particle collides as a circle.

 A placement is the matrix that was used to draw something. Pass NULL for things
 drawn without one.
 */

#include <withbones/matrix.h>
#include <withbones/blaster.h>

typedef struct {
  wb_point_t point; // halfway between the two particles that touch
  wb_particle_t a;  // copies, before their placement is applied
  wb_particle_t b;
} wb_collision_t;

// These return whether anything touches. The collision may be NULL, and is
// only filled in when something does. A sprite needs its texture to tell which parts
// are visible. Pass NULL if all of it is.
bool wb_collision_between_particles(wb_collision_t* collision, wb_blaster_t* a,
                                    const wb_matrix_t* placement_a, wb_blaster_t* b,
                                    const wb_matrix_t* placement_b);

#ifndef WB_MESH_ONLY
bool wb_collision_between_sprites(wb_collision_t* collision, wb_sprite_t* a, wb_texture_t* texture_a,
                                  const wb_matrix_t* placement_a, wb_sprite_t* b, wb_texture_t* texture_b,
                                  const wb_matrix_t* placement_b);
// Textures are centred on their placement at one unit per pixel.
bool wb_collision_between_textures(wb_collision_t* collision, wb_texture_t* a, const wb_matrix_t* placement_a,
                                   wb_texture_t* b, const wb_matrix_t* placement_b);
bool wb_collision_between_texture_and_sprite(wb_collision_t* collision, wb_texture_t* a,
                                             const wb_matrix_t* placement_a, wb_sprite_t* b,
                                             wb_texture_t* texture_b, const wb_matrix_t* placement_b);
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
                                   wb_sprite_t* obstacle, wb_texture_t* texture,
                                   const wb_matrix_t* obstacle_placement, wb_bounce_t bounce);
int wb_collision_bounce_off_texture(wb_blaster_t* particles, const wb_matrix_t* placement,
                                    wb_texture_t* obstacle, const wb_matrix_t* obstacle_placement,
                                    wb_bounce_t bounce);
#endif

#endif
