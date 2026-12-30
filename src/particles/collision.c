// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See LICENSE.

// How collisions work
//
// Everything is compared as particles, and each particle is a circle.
// wb_collision_between_particles finds where two groups touch, and
// wb_collision_bounce_off_particles turns one group back from another.
//
// The other functions stamp a mesh, sprite or texture into particles first and then
// call one of those two. Only its visible parts become particles, so empty corners
// never touch anything.

#include <withbones/collision.h>
#include <math.h>
#include <stddef.h>

// Where a group of particles is drawn.
typedef struct {
  wb_matrix_t matrix;
  float scale; // the matrix's, worked out once for all the particles
} placement_t;

typedef struct {
  wb_point_t centre;
  float radius;
} circle_t;

typedef struct {
  float left, right, bottom, top;
} bounds_t;

// Particles along the longer side of a stamp, unless a bounce asks for another number.
enum { STAMP_RESOLUTION = 20, FINEST_STAMP = 100 };

static bool touches_any(circle_t circle, wb_blaster_t* obstacle, const placement_t* placement);
static wb_point_t way_out(circle_t circle, wb_blaster_t* obstacle, const placement_t* placement);
static int stamp_resolution(wb_bounce_t bounce);
static int bounce_and_free(wb_blaster_t* particles, const wb_matrix_t* placement, wb_blaster_t* stamp,
                           const wb_matrix_t* stamp_placement, wb_bounce_t bounce);
static wb_blaster_t* stamp_mesh(wb_mesh_t* mesh, wb_image_t image, int resolution);

static bool collide_and_free(wb_collision_t* collision, wb_blaster_t* a, const wb_matrix_t* placement_a,
                             wb_blaster_t* b, const wb_matrix_t* placement_b);
static wb_blaster_t* stamp_sprite(wb_sprite_t* sprite, wb_texture_t* texture, int resolution);
static wb_blaster_t* stamp_texture(wb_texture_t* texture, int resolution);
static bounds_t bounds_of_sprite(wb_sprite_t* sprite, const wb_matrix_t* placement);
static bounds_t bounds_of_texture(wb_texture_t* texture, const wb_matrix_t* placement);
static bounds_t bounds_of_rect(wb_rect_t rect, const wb_matrix_t* placement);
static wb_rect_t rect_of_texture(wb_texture_t* texture);

static bounds_t bounds_of_particles(wb_blaster_t* blaster, const placement_t* placement);
static bounds_t bounds_of_circle(circle_t circle);
static bool bounds_touch(bounds_t a, bounds_t b);
static void grow_to_fit(bounds_t* bounds, circle_t circle);
static placement_t placement_from(const wb_matrix_t* matrix);
static circle_t place_particle(const placement_t* placement, const wb_particle_t* particle);
static bool circles_touch(circle_t a, circle_t b);

// ---- Particles against particles ----

bool wb_collision_between_particles(wb_collision_t* collision, wb_blaster_t* a,
                                    const wb_matrix_t* placement_a, wb_blaster_t* b,
                                    const wb_matrix_t* placement_b)
{
  const placement_t place_a = placement_from(placement_a), place_b = placement_from(placement_b);
  const wb_particle_t* particles_a = wb_blaster_particles(a);
  const wb_particle_t* particles_b = wb_blaster_particles(b);
  const bounds_t bounds_b = bounds_of_particles(b, &place_b);

  for (int i = 0; i < wb_blaster_particle_count(a); ++i)
  {
    circle_t circle_a = place_particle(&place_a, &particles_a[i]);
    if (!bounds_touch(bounds_of_circle(circle_a), bounds_b)) continue;
    for (int j = 0; j < wb_blaster_particle_count(b); ++j)
    {
      circle_t circle_b = place_particle(&place_b, &particles_b[j]);
      if (!circles_touch(circle_a, circle_b)) continue;
      if (collision != NULL)
      {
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

int wb_collision_bounce_off_particles(wb_blaster_t* blaster, const wb_matrix_t* placement,
                                      wb_blaster_t* obstacle, const wb_matrix_t* obstacle_placement,
                                      wb_bounce_t bounce)
{
  const placement_t place = placement_from(placement);
  const placement_t obstacle_place = placement_from(obstacle_placement);
  if (wb_matrix_is_flat(&place.matrix)) return 0;
  const bounds_t obstacle_bounds = bounds_of_particles(obstacle, &obstacle_place);
  wb_particle_t* particles = wb_blaster_particles(blaster);
  int bounced = 0;

  for (int i = 0; i < wb_blaster_particle_count(blaster); ++i)
  {
    wb_particle_t* particle = &particles[i];
    circle_t circle = place_particle(&place, particle);
    if (!bounds_touch(bounds_of_circle(circle), obstacle_bounds)) continue;
    // Most particles stop here, which saves finding the way out for them.
    if (!touches_any(circle, obstacle, &obstacle_place)) continue;
    wb_point_t out = way_out(circle, obstacle, &obstacle_place);
    if (out.x == 0 && out.y == 0) continue;
    if (bounce.only_up) out = wb_point(0, 1);

    wb_point_t velocity = wb_matrix_transform_direction(&place.matrix, particle->velocity);
    velocity.x -= bounce.obstacle_velocity.x;
    velocity.y -= bounce.obstacle_velocity.y;
    float leaving = velocity.x * out.x + velocity.y * out.y;
    if (leaving >= 0) continue;

    float push = -(1 + bounce.bounciness) * leaving;
    wb_point_t change = wb_matrix_untransform_direction(&place.matrix, wb_point(push * out.x, push * out.y));
    particle->velocity.x += change.x;
    particle->velocity.y += change.y;
    if (bounce.end_immortality) particle->immortal = false;
    ++bounced;
  }
  return bounced;
}

// ---- Meshes, sprites and textures ----

int wb_collision_bounce_off_mesh(wb_blaster_t* particles, const wb_matrix_t* placement, wb_mesh_t* obstacle,
                                 wb_image_t image, const wb_matrix_t* obstacle_placement, wb_bounce_t bounce)
{
  return bounce_and_free(particles, placement, stamp_mesh(obstacle, image, stamp_resolution(bounce)),
                         obstacle_placement, bounce);
}

int wb_collision_bounce_off_sprite(wb_blaster_t* particles, const wb_matrix_t* placement,
                                   wb_sprite_t* obstacle, wb_texture_t* texture,
                                   const wb_matrix_t* obstacle_placement, wb_bounce_t bounce)
{
  return bounce_and_free(particles, placement, stamp_sprite(obstacle, texture, stamp_resolution(bounce)),
                         obstacle_placement, bounce);
}

int wb_collision_bounce_off_texture(wb_blaster_t* particles, const wb_matrix_t* placement,
                                    wb_texture_t* obstacle, const wb_matrix_t* obstacle_placement,
                                    wb_bounce_t bounce)
{
  return bounce_and_free(particles, placement, stamp_texture(obstacle, stamp_resolution(bounce)),
                         obstacle_placement, bounce);
}

bool wb_collision_between_sprites(wb_collision_t* collision, wb_sprite_t* a, wb_texture_t* texture_a,
                                  const wb_matrix_t* placement_a, wb_sprite_t* b, wb_texture_t* texture_b,
                                  const wb_matrix_t* placement_b)
{
  if (!bounds_touch(bounds_of_sprite(a, placement_a), bounds_of_sprite(b, placement_b))) return false;
  return collide_and_free(collision, stamp_sprite(a, texture_a, STAMP_RESOLUTION), placement_a,
                          stamp_sprite(b, texture_b, STAMP_RESOLUTION), placement_b);
}

bool wb_collision_between_textures(wb_collision_t* collision, wb_texture_t* a, const wb_matrix_t* placement_a,
                                   wb_texture_t* b, const wb_matrix_t* placement_b)
{
  if (!bounds_touch(bounds_of_texture(a, placement_a), bounds_of_texture(b, placement_b))) return false;
  return collide_and_free(collision, stamp_texture(a, STAMP_RESOLUTION), placement_a,
                          stamp_texture(b, STAMP_RESOLUTION), placement_b);
}

bool wb_collision_between_texture_and_sprite(wb_collision_t* collision, wb_texture_t* a,
                                             const wb_matrix_t* placement_a, wb_sprite_t* b,
                                             wb_texture_t* texture_b, const wb_matrix_t* placement_b)
{
  if (!bounds_touch(bounds_of_texture(a, placement_a), bounds_of_sprite(b, placement_b))) return false;
  return collide_and_free(collision, stamp_texture(a, STAMP_RESOLUTION), placement_a,
                          stamp_sprite(b, texture_b, STAMP_RESOLUTION), placement_b);
}

// ---- Helpers for bouncing ----

static bool touches_any(circle_t circle, wb_blaster_t* obstacle, const placement_t* placement)
{
  const wb_particle_t* particles = wb_blaster_particles(obstacle);
  for (int i = 0; i < wb_blaster_particle_count(obstacle); ++i)
  {
    if (circles_touch(circle, place_particle(placement, &particles[i]))) return true;
  }
  return false;
}

// Points out of the obstacle, for a circle that touches it. The few particles a small
// circle touches say little about the surface, so this looks at all those nearby. They
// lie to one side of a circle at the surface, but surround one deep inside, which gives
// zero.
static wb_point_t way_out(circle_t circle, wb_blaster_t* obstacle, const placement_t* placement)
{
  const wb_particle_t* particles = wb_blaster_particles(obstacle);
  wb_point_t out = {0, 0};
  float total = 0;
  for (int i = 0; i < wb_blaster_particle_count(obstacle); ++i)
  {
    circle_t other = place_particle(placement, &particles[i]);
    float x = circle.centre.x - other.centre.x, y = circle.centre.y - other.centre.y;
    float distance = sqrtf(x * x + y * y);
    if (distance > circle.radius + 6 * other.radius) continue;
    out.x += x;
    out.y += y;
    total += distance;
  }
  float length = sqrtf(out.x * out.x + out.y * out.y);
  if (length <= total * 0.25f) return wb_point(0, 0);
  return wb_point(out.x / length, out.y / length);
}

static int bounce_and_free(wb_blaster_t* particles, const wb_matrix_t* placement, wb_blaster_t* stamp,
                           const wb_matrix_t* stamp_placement, wb_bounce_t bounce)
{
  if (stamp == NULL) return 0;
  int bounced = wb_collision_bounce_off_particles(particles, placement, stamp, stamp_placement, bounce);
  wb_blaster_free(stamp);
  return bounced;
}

// ---- Helpers for stamps ----

static int stamp_resolution(wb_bounce_t bounce)
{
  if (bounce.resolution <= 0) return STAMP_RESOLUTION;
  return bounce.resolution < FINEST_STAMP ? bounce.resolution : FINEST_STAMP;
}

// Stamps may be NULL if memory runs out. The caller frees them.
static wb_blaster_t* stamp_mesh(wb_mesh_t* mesh, wb_image_t image, int resolution)
{
  wb_blaster_t* stamp = wb_blaster_alloc(resolution * resolution);
  if (stamp == NULL) return NULL;
  wb_blaster_add_mesh(stamp, mesh, image, wb_point(0, 0), (wb_burst_t){.resolution = resolution});
  wb_blaster_launch(stamp);
  return stamp;
}

static wb_blaster_t* stamp_sprite(wb_sprite_t* sprite, wb_texture_t* texture, int resolution)
{
  wb_image_t image = wb_texture_get_image(texture);
  return stamp_mesh(wb_sprite_render_to_mesh(sprite), image, resolution);
}

static wb_blaster_t* stamp_texture(wb_texture_t* texture, int resolution)
{
  wb_blaster_t* stamp = wb_blaster_alloc(resolution * resolution);
  if (stamp == NULL) return NULL;
  wb_blaster_add_texture(stamp, texture, rect_of_texture(texture), (wb_burst_t){.resolution = resolution});
  wb_blaster_launch(stamp);
  return stamp;
}

static bool collide_and_free(wb_collision_t* collision, wb_blaster_t* a, const wb_matrix_t* placement_a,
                             wb_blaster_t* b, const wb_matrix_t* placement_b)
{
  bool touching = false;
  if (a != NULL && b != NULL)
    touching = wb_collision_between_particles(collision, a, placement_a, b, placement_b);
  wb_blaster_free(a);
  wb_blaster_free(b);
  return touching;
}

// ---- Bounds, to skip the detailed test for things far apart ----

static const bounds_t nothing = {INFINITY, -INFINITY, INFINITY, -INFINITY};

static bounds_t bounds_of_particles(wb_blaster_t* blaster, const placement_t* placement)
{
  const wb_particle_t* particles = wb_blaster_particles(blaster);
  bounds_t bounds = nothing;
  for (int i = 0; i < wb_blaster_particle_count(blaster); ++i)
    grow_to_fit(&bounds, place_particle(placement, &particles[i]));
  return bounds;
}

static bounds_t bounds_of_circle(circle_t circle)
{
  bounds_t bounds = nothing;
  grow_to_fit(&bounds, circle);
  return bounds;
}

static bounds_t bounds_of_sprite(wb_sprite_t* sprite, const wb_matrix_t* placement)
{
  return bounds_of_rect(wb_mesh_bounds(wb_sprite_render_to_mesh(sprite)), placement);
}

static bounds_t bounds_of_texture(wb_texture_t* texture, const wb_matrix_t* placement)
{
  return bounds_of_rect(rect_of_texture(texture), placement);
}

static bounds_t bounds_of_rect(wb_rect_t rect, const wb_matrix_t* placement)
{
  const placement_t place = placement_from(placement);
  bounds_t bounds = nothing;
  for (int i = 0; i < 4; ++i)
  {
    wb_vertex_t corner =
        wb_vertex_xy(rect.origin.x + i % 2 * rect.size.width, rect.origin.y + i / 2 * rect.size.height);
    wb_matrix_transform_vertex(&place.matrix, &corner);
    grow_to_fit(&bounds, (circle_t){{corner.x, corner.y}, 0});
  }
  return bounds;
}

static wb_rect_t rect_of_texture(wb_texture_t* texture)
{
  wb_image_t image = wb_texture_get_image(texture);
  return wb_rect(-image.width / 2.0f, -image.height / 2.0f, image.width, image.height);
}

static bool bounds_touch(bounds_t a, bounds_t b)
{
  return a.left <= b.right && b.left <= a.right && a.bottom <= b.top && b.bottom <= a.top;
}

static void grow_to_fit(bounds_t* bounds, circle_t circle)
{
  bounds->left = fminf(bounds->left, circle.centre.x - circle.radius);
  bounds->right = fmaxf(bounds->right, circle.centre.x + circle.radius);
  bounds->bottom = fminf(bounds->bottom, circle.centre.y - circle.radius);
  bounds->top = fmaxf(bounds->top, circle.centre.y + circle.radius);
}

// ---- Placement ----

static placement_t placement_from(const wb_matrix_t* matrix)
{
  if (matrix == NULL) return (placement_t){wb_matrix_identity(), 1};
  return (placement_t){*matrix, wb_matrix_get_scale(matrix)};
}

static circle_t place_particle(const placement_t* placement, const wb_particle_t* particle)
{
  wb_vertex_t centre = wb_vertex_xy(particle->position.x, particle->position.y);
  wb_matrix_transform_vertex(&placement->matrix, &centre);
  return (circle_t){{centre.x, centre.y}, particle->size / 2 * placement->scale};
}

static bool circles_touch(circle_t a, circle_t b)
{
  float x = a.centre.x - b.centre.x, y = a.centre.y - b.centre.y, reach = a.radius + b.radius;
  return x * x + y * y <= reach * reach;
}
