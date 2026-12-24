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

#include <withbones/collision.h>
#include <math.h>
#include <stddef.h>

// ---- Placement ----

static wb_matrix_t matrix_or_identity(const wb_matrix_t* placement) {
  return placement ? *placement : wb_matrix_identity();
}

static wb_point_t place_point(const wb_matrix_t* placement, wb_point_t point) {
  wb_vertex_t vertex = wb_vertex_xy(point.x, point.y);
  wb_matrix_transform_vertex(placement, &vertex);
  return wb_point(vertex.x, vertex.y);
}

// Directions turn and stretch with the placement, but do not move with it.
static wb_point_t place_direction(const wb_matrix_t* placement, wb_point_t direction) {
  return wb_point(direction.x * placement->m11 + direction.y * placement->m21,
                  direction.x * placement->m12 + direction.y * placement->m22);
}

// The reverse of place_direction. The placement must not squash everything flat.
static wb_point_t unplace_direction(const wb_matrix_t* placement, wb_point_t direction) {
  float area = placement->m11 * placement->m22 - placement->m12 * placement->m21;
  return wb_point((direction.x * placement->m22 - direction.y * placement->m21) / area,
                  (direction.y * placement->m11 - direction.x * placement->m12) / area);
}

static bool is_flat(const wb_matrix_t* placement) {
  return placement->m11 * placement->m22 == placement->m12 * placement->m21;
}

typedef struct {
  wb_point_t centre;
  float radius;
} circle_t;

static circle_t place_particle(const wb_matrix_t* placement, const wb_particle_t* particle) {
  float scale = sqrtf(placement->m11 * placement->m11 + placement->m12 * placement->m12);
  return (circle_t){place_point(placement, particle->position), particle->size / 2 * scale};
}

static bool circles_touch(circle_t a, circle_t b) {
  float x = a.centre.x - b.centre.x, y = a.centre.y - b.centre.y, reach = a.radius + b.radius;
  return x * x + y * y <= reach * reach;
}

// ---- Bounds, to skip the detailed test for things far apart ----

typedef struct {
  float left, right, bottom, top;
} bounds_t;

static const bounds_t nothing = {INFINITY, -INFINITY, INFINITY, -INFINITY};

static void grow_to_fit(bounds_t* bounds, circle_t circle) {
  bounds->left = fminf(bounds->left, circle.centre.x - circle.radius);
  bounds->right = fmaxf(bounds->right, circle.centre.x + circle.radius);
  bounds->bottom = fminf(bounds->bottom, circle.centre.y - circle.radius);
  bounds->top = fmaxf(bounds->top, circle.centre.y + circle.radius);
}

static bool bounds_touch(bounds_t a, bounds_t b) {
  return a.left <= b.right && b.left <= a.right && a.bottom <= b.top && b.bottom <= a.top;
}

static bounds_t bounds_of_circle(circle_t circle) {
  bounds_t bounds = nothing;
  grow_to_fit(&bounds, circle);
  return bounds;
}

static bounds_t bounds_of_particles(wb_blaster_t* blaster, const wb_matrix_t* placement) {
  const wb_particle_t* particles = wb_blaster_particles(blaster);
  bounds_t bounds = nothing;
  for (int i = 0; i < wb_blaster_particle_count(blaster); ++i)
    grow_to_fit(&bounds, place_particle(placement, &particles[i]));
  return bounds;
}

// ---- Particles against particles ----

bool wb_collision_between_particles(wb_collision_t* collision, wb_blaster_t* a,
                                    const wb_matrix_t* placement_a, wb_blaster_t* b,
                                    const wb_matrix_t* placement_b) {
  const wb_matrix_t matrix_a = matrix_or_identity(placement_a), matrix_b = matrix_or_identity(placement_b);
  const wb_particle_t* particles_a = wb_blaster_particles(a);
  const wb_particle_t* particles_b = wb_blaster_particles(b);
  const bounds_t bounds_b = bounds_of_particles(b, &matrix_b);

  for (int i = 0; i < wb_blaster_particle_count(a); ++i) {
    circle_t circle_a = place_particle(&matrix_a, &particles_a[i]);
    if (!bounds_touch(bounds_of_circle(circle_a), bounds_b)) continue;
    for (int j = 0; j < wb_blaster_particle_count(b); ++j) {
      circle_t circle_b = place_particle(&matrix_b, &particles_b[j]);
      if (!circles_touch(circle_a, circle_b)) continue;
      if (collision) {
        collision->point = wb_point((circle_a.centre.x + circle_b.centre.x) / 2,
                                    (circle_a.centre.y + circle_b.centre.y) / 2);
        collision->a = particles_a[i];
        collision->b = particles_b[j];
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
static wb_point_t way_out(circle_t circle, wb_blaster_t* obstacle, const wb_matrix_t* placement) {
  const wb_particle_t* particles = wb_blaster_particles(obstacle);
  wb_point_t out = {0, 0};
  float total = 0;
  bool touches = false;
  for (int i = 0; i < wb_blaster_particle_count(obstacle); ++i) {
    circle_t other = place_particle(placement, &particles[i]);
    float x = circle.centre.x - other.centre.x, y = circle.centre.y - other.centre.y;
    float distance = sqrtf(x * x + y * y);
    if (distance > circle.radius + 6 * other.radius) continue;
    touches = touches || circles_touch(circle, other);
    out.x += x;
    out.y += y;
    total += distance;
  }
  float length = sqrtf(out.x * out.x + out.y * out.y);
  if (!touches || length <= total * 0.25f) return wb_point(0, 0);
  return wb_point(out.x / length, out.y / length);
}

int wb_collision_bounce_off_particles(wb_blaster_t* blaster, const wb_matrix_t* placement,
                                      wb_blaster_t* obstacle, const wb_matrix_t* obstacle_placement,
                                      wb_bounce_t bounce) {
  const wb_matrix_t matrix = matrix_or_identity(placement),
                    obstacle_matrix = matrix_or_identity(obstacle_placement);
  if (is_flat(&matrix)) return 0;
  const bounds_t obstacle_bounds = bounds_of_particles(obstacle, &obstacle_matrix);
  wb_particle_t* particles = wb_blaster_particles(blaster);
  int bounced = 0;

  for (int i = 0; i < wb_blaster_particle_count(blaster); ++i) {
    wb_particle_t* particle = &particles[i];
    circle_t circle = place_particle(&matrix, particle);
    if (!bounds_touch(bounds_of_circle(circle), obstacle_bounds)) continue;
    wb_point_t out = way_out(circle, obstacle, &obstacle_matrix);
    if (out.x == 0 && out.y == 0) continue;
    if (bounce.only_up) out = wb_point(0, 1);

    wb_point_t velocity = place_direction(&matrix, particle->velocity);
    velocity.x -= bounce.obstacle_velocity.x;
    velocity.y -= bounce.obstacle_velocity.y;
    float leaving = velocity.x * out.x + velocity.y * out.y;
    if (leaving >= 0) continue;

    float push = -(1 + bounce.bounciness) * leaving;
    wb_point_t change = unplace_direction(&matrix, wb_point(push * out.x, push * out.y));
    particle->velocity.x += change.x;
    particle->velocity.y += change.y;
    if (bounce.end_immortality) particle->immortal = false;
    ++bounced;
  }
  return bounced;
}

// ---- Stamps of meshes, sprites and textures ----

enum { STAMP_RESOLUTION = 20, FINEST_STAMP = 100 };

static int stamp_resolution(wb_bounce_t bounce) {
  if (bounce.resolution <= 0) return STAMP_RESOLUTION;
  return bounce.resolution < FINEST_STAMP ? bounce.resolution : FINEST_STAMP;
}

// Stamps may be NULL if memory runs out. The caller frees them.
static wb_blaster_t* stamp_mesh(wb_mesh_t* mesh, wb_image_t image, int resolution) {
  wb_blaster_t* stamp = wb_blaster_alloc(resolution * resolution);
  if (!stamp) return NULL;
  wb_blaster_add_mesh(stamp, mesh, image, wb_point(0, 0), (wb_burst_t){.resolution = resolution});
  wb_blaster_launch(stamp);
  return stamp;
}

static int bounce_and_free(wb_blaster_t* particles, const wb_matrix_t* placement, wb_blaster_t* obstacle,
                           const wb_matrix_t* obstacle_placement, wb_bounce_t bounce) {
  if (!obstacle) return 0;
  int bounced = wb_collision_bounce_off_particles(particles, placement, obstacle, obstacle_placement, bounce);
  wb_blaster_free(obstacle);
  return bounced;
}

int wb_collision_bounce_off_mesh(wb_blaster_t* particles, const wb_matrix_t* placement, wb_mesh_t* obstacle,
                                 wb_image_t image, const wb_matrix_t* obstacle_placement,
                                 wb_bounce_t bounce) {
  return bounce_and_free(particles, placement, stamp_mesh(obstacle, image, stamp_resolution(bounce)),
                         obstacle_placement, bounce);
}

#ifndef WB_MESH_ONLY

static wb_rect_t rect_of_texture(wb_texture_t* texture) {
  wb_size_t size = wb_texture_size(texture);
  return wb_rect(-size.width / 2, -size.height / 2, size.width, size.height);
}

static bounds_t bounds_of_rect(wb_rect_t rect, const wb_matrix_t* placement) {
  const wb_matrix_t matrix = matrix_or_identity(placement);
  bounds_t bounds = nothing;
  for (int i = 0; i < 4; ++i) {
    wb_point_t corner = {rect.origin.x + i % 2 * rect.size.width, rect.origin.y + i / 2 * rect.size.height};
    grow_to_fit(&bounds, (circle_t){place_point(&matrix, corner), 0});
  }
  return bounds;
}

static bounds_t bounds_of_sprite(wb_sprite_t* sprite, const wb_matrix_t* placement) {
  return bounds_of_rect(wb_mesh_bounds(wb_sprite_render_to_mesh(sprite)), placement);
}

static bounds_t bounds_of_texture(wb_texture_t* texture, const wb_matrix_t* placement) {
  return bounds_of_rect(rect_of_texture(texture), placement);
}

static wb_blaster_t* stamp_sprite(wb_sprite_t* sprite, int resolution) {
  wb_image_t image = wb_texture_get_image(wb_sprite_get_texture(sprite));
  return stamp_mesh(wb_sprite_render_to_mesh(sprite), image, resolution);
}

static wb_blaster_t* stamp_texture(wb_texture_t* texture, int resolution) {
  wb_blaster_t* stamp = wb_blaster_alloc(resolution * resolution);
  if (!stamp) return NULL;
  wb_blaster_add_texture(stamp, texture, rect_of_texture(texture), (wb_burst_t){.resolution = resolution});
  wb_blaster_launch(stamp);
  return stamp;
}

static bool collide_and_free(wb_collision_t* collision, wb_blaster_t* a, const wb_matrix_t* placement_a,
                             wb_blaster_t* b, const wb_matrix_t* placement_b) {
  bool touching = a && b && wb_collision_between_particles(collision, a, placement_a, b, placement_b);
  wb_blaster_free(a);
  wb_blaster_free(b);
  return touching;
}

bool wb_collision_between_sprites(wb_collision_t* collision, wb_sprite_t* a, const wb_matrix_t* placement_a,
                                  wb_sprite_t* b, const wb_matrix_t* placement_b) {
  if (!bounds_touch(bounds_of_sprite(a, placement_a), bounds_of_sprite(b, placement_b))) return false;
  return collide_and_free(collision, stamp_sprite(a, STAMP_RESOLUTION), placement_a,
                          stamp_sprite(b, STAMP_RESOLUTION), placement_b);
}

bool wb_collision_between_textures(wb_collision_t* collision, wb_texture_t* a, const wb_matrix_t* placement_a,
                                   wb_texture_t* b, const wb_matrix_t* placement_b) {
  if (!bounds_touch(bounds_of_texture(a, placement_a), bounds_of_texture(b, placement_b))) return false;
  return collide_and_free(collision, stamp_texture(a, STAMP_RESOLUTION), placement_a,
                          stamp_texture(b, STAMP_RESOLUTION), placement_b);
}

bool wb_collision_between_texture_and_sprite(wb_collision_t* collision, wb_texture_t* a,
                                             const wb_matrix_t* placement_a, wb_sprite_t* b,
                                             const wb_matrix_t* placement_b) {
  if (!bounds_touch(bounds_of_texture(a, placement_a), bounds_of_sprite(b, placement_b))) return false;
  return collide_and_free(collision, stamp_texture(a, STAMP_RESOLUTION), placement_a,
                          stamp_sprite(b, STAMP_RESOLUTION), placement_b);
}

int wb_collision_bounce_off_sprite(wb_blaster_t* particles, const wb_matrix_t* placement,
                                   wb_sprite_t* obstacle, const wb_matrix_t* obstacle_placement,
                                   wb_bounce_t bounce) {
  return bounce_and_free(particles, placement, stamp_sprite(obstacle, stamp_resolution(bounce)),
                         obstacle_placement, bounce);
}

int wb_collision_bounce_off_texture(wb_blaster_t* particles, const wb_matrix_t* placement,
                                    wb_texture_t* obstacle, const wb_matrix_t* obstacle_placement,
                                    wb_bounce_t bounce) {
  return bounce_and_free(particles, placement, stamp_texture(obstacle, stamp_resolution(bounce)),
                         obstacle_placement, bounce);
}
#endif
