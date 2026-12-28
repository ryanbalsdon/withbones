// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// How a blaster works
//
// A blaster holds particles in flight and the cannons that fire them. Launching
// fires every cannon once, while there is room. wb_blaster_advance_time moves the
// particles, and also launches by itself if the settings give a rate.
// wb_blaster_render_to_mesh draws them.
//
// A stamp blows a picture up. It lays a grid over the picture and adds a cannon for
// each visible cell, in its colour and aimed away from the centre of the blast.

#include <withbones/blaster.h>
#include "storage.h"
#include <math.h>

WB_DEFINE_ARRAY(cannons, wb_cannon_t)

struct wb_blaster {
  wb_blaster_settings_t settings;
  cannons_t cannons;
  float since_launch;    // seconds since the last launch that was due
  uint32_t random_state; // see random_between
  wb_mesh_t* mesh;       // rebuilt by every draw

  int capacity, count;
  wb_particle_t particles[]; // the ones in flight come first
};

// How many cells a stamp is cut into.
typedef struct {
  int columns, rows;
} grid_t;

// Stamps leave out cells with less alpha than this.
static const float faintest = 0.01f;

static void move_particles(wb_blaster_t* self, int first, float delta);
static void move_particle(wb_blaster_t* self, wb_particle_t* particle, float delta);
static void bounce_off_floor(wb_blaster_t* self, wb_particle_t* particle);
static float youth(const wb_blaster_t* self, const wb_particle_t* particle);
static wb_particle_t fire(wb_blaster_t* self, const wb_cannon_t* cannon);
static float random_between(wb_blaster_t* self, float low, float high);
static wb_point_t turned(wb_point_t direction, float angle);
static float dot(wb_point_t a, wb_point_t b);
static void push(wb_point_t* point, wb_point_t direction, float distance);
static grid_t grid_for(wb_rect_t rect, int resolution);
static int add_cell(wb_blaster_t* self, wb_rect_t rect, grid_t grid, int column, int row, wb_colour_t colour,
                    wb_burst_t burst);

// ---- Create and free ----

wb_blaster_t* wb_blaster_alloc(int capacity)
{
  if (capacity <= 0 || capacity > INT_MAX / 24) return NULL;
  wb_blaster_t* self = calloc(1, sizeof(*self) + capacity * sizeof(wb_particle_t));
  if (self == NULL) return NULL;
  self->mesh = wb_mesh_alloc();
  if (self->mesh == NULL) return wb_blaster_free(self);
  self->capacity = capacity;
  return wb_blaster_reset(self);
}

wb_blaster_t* wb_blaster_reset(wb_blaster_t* self)
{
  self->settings = (wb_blaster_settings_t){.life = 1,
                                           .size_scale = 1,
                                           .floor_bounciness = 0.5f,
                                           .floor_roughness = 0.5f,
                                           .burst_scatter = 0.25f,
                                           .shrink = true};
  cannons_shrink_to(&self->cannons, 0);
  self->count = 0;
  self->since_launch = 0;
  self->random_state = 1;
  return self;
}

wb_blaster_t* wb_blaster_free(wb_blaster_t* self)
{
  if (self == NULL) return NULL;
  wb_mesh_free(self->mesh);
  cannons_free(&self->cannons);
  free(self);
  return NULL;
}

wb_blaster_settings_t* wb_blaster_settings(wb_blaster_t* self)
{
  return &self->settings;
}

// ---- Move ----

void wb_blaster_advance_time(wb_blaster_t* self, float delta)
{
  if (!isfinite(delta) || delta <= 0) return;
  move_particles(self, 0, delta);

  float rate = self->settings.launches_per_second;
  if (!isfinite(rate) || rate <= 0)
  {
    self->since_launch = 0;
    return;
  }
  // Launches due during this step have already been flying for part of it.
  self->since_launch += delta;
  int due = (int)fminf(self->since_launch * rate, 10000);
  for (int later = due - 1; later >= 0; --later)
  {
    int first = self->count;
    wb_blaster_launch(self);
    move_particles(self, first, self->since_launch - (due - later) / rate);
  }
  self->since_launch = fmaxf(self->since_launch - due / rate, 0);
}

int wb_blaster_launch(wb_blaster_t* self)
{
  int launched = 0;
  while (launched < cannons_count(&self->cannons) && self->count < self->capacity)
    self->particles[self->count++] = fire(self, cannons_at(&self->cannons, launched++));
  return launched;
}

wb_particle_t* wb_blaster_particles(wb_blaster_t* self)
{
  return self->particles;
}

int wb_blaster_particle_count(const wb_blaster_t* self)
{
  return self->count;
}

// ---- Draw ----

wb_mesh_t* wb_blaster_render_to_mesh(wb_blaster_t* self)
{
  wb_mesh_increase_capacity_to(self->mesh, self->capacity * 6);
  wb_mesh_remove_vertices(self->mesh);
  for (int i = 0; i < self->count; ++i)
  {
    const wb_particle_t* particle = &self->particles[i];
    wb_colour_t colour = particle->colour;
    if (self->settings.fade) colour.alpha *= youth(self, particle);
    wb_mesh_add_rect(self->mesh,
                     wb_rect(particle->position.x - particle->size / 2,
                             particle->position.y - particle->size / 2, particle->size, particle->size),
                     colour);
  }
  return self->mesh;
}

// ---- Cannons ----

int wb_blaster_add_cannon(wb_blaster_t* self, wb_cannon_t cannon)
{
  return cannons_add(&self->cannons, cannon) ? 1 : 0;
}

int wb_blaster_add_rain(wb_blaster_t* self, wb_point_t left, wb_point_t right, float speed)
{
  return wb_blaster_add_cannon(
      self, (wb_cannon_t){.position = {(left.x + right.x) / 2, (left.y + right.y) / 2},
                          .spray_source = {fabsf(right.x - left.x), fabsf(right.y - left.y)},
                          .velocity = {0, -speed},
                          .colour = {0.2f, 0.3f, 0.9f, 0.8f},
                          .size = 5,
                          .immortal = true});
}

void wb_blaster_remove_cannons(wb_blaster_t* self)
{
  cannons_shrink_to(&self->cannons, 0);
}

// ---- Stamps ----

int wb_blaster_add_image(wb_blaster_t* self, wb_image_t image, wb_rect_t rect, wb_burst_t burst)
{
  if (image.pixels == NULL || image.width <= 0 || image.height <= 0) return 0;
  grid_t grid = grid_for(rect, burst.resolution);
  int before = cannons_count(&self->cannons);
  for (int column = 0; column < grid.columns; ++column)
  {
    for (int row = 0; row < grid.rows; ++row)
    {
      // Use the pixel under the middle of the cell. Images start at the top.
      int x = (int)((column + 0.5f) / grid.columns * image.width);
      int y = image.height - 1 - (int)((row + 0.5f) / grid.rows * image.height);
      const unsigned char* pixel = image.pixels + 4 * ((size_t)y * image.width + x);
      const wb_colour_t colour = {pixel[0] / 255.0f, pixel[1] / 255.0f, pixel[2] / 255.0f, pixel[3] / 255.0f};
      if (colour.alpha < faintest) continue;
      if (!add_cell(self, rect, grid, column, row, colour, burst))
      {
        cannons_shrink_to(&self->cannons, before);
        return 0;
      }
    }
  }
  return cannons_count(&self->cannons) - before;
}

int wb_blaster_add_mesh(wb_blaster_t* self, wb_mesh_t* mesh, wb_image_t image, wb_point_t lower_left,
                        wb_burst_t burst)
{
  // Limbs can swing outside a sprite's unit square, so cover the whole mesh.
  wb_rect_t rect = wb_mesh_bounds(mesh);
  grid_t grid = grid_for(rect, burst.resolution);
  if (grid.columns == 0) return 0;
  float* picture = malloc((size_t)grid.columns * grid.rows * 4 * sizeof(float));
  if (picture == NULL) return 0;
  wb_mesh_render_rect_to_data(mesh, rect, picture, wb_size(grid.columns, grid.rows), image);
  rect.origin.x += lower_left.x;
  rect.origin.y += lower_left.y;

  int before = cannons_count(&self->cannons);
  for (int column = 0; column < grid.columns; ++column)
  {
    for (int row = 0; row < grid.rows; ++row)
    {
      float* pixel = picture + 4 * ((size_t)column * grid.rows + row);
      float alpha = pixel[3];
      if (alpha < faintest) continue;
      // The picture's colours are multiplied by alpha and ours are not.
      const wb_colour_t colour = {pixel[0] / alpha, pixel[1] / alpha, pixel[2] / alpha, alpha};
      if (!add_cell(self, rect, grid, column, row, colour, burst))
      {
        cannons_shrink_to(&self->cannons, before);
        free(picture);
        return 0;
      }
    }
  }
  free(picture);
  return cannons_count(&self->cannons) - before;
}

#ifndef WB_MESH_ONLY
int wb_blaster_add_texture(wb_blaster_t* self, wb_texture_t* texture, wb_rect_t rect, wb_burst_t burst)
{
  return wb_blaster_add_image(self, wb_texture_get_image(texture), rect, burst);
}

int wb_blaster_add_sprite(wb_blaster_t* self, wb_sprite_t* sprite, wb_texture_t* texture,
                          wb_point_t lower_left, wb_burst_t burst)
{
  wb_image_t image = wb_texture_get_image(texture);
  return wb_blaster_add_mesh(self, wb_sprite_render_to_mesh(sprite), image, lower_left, burst);
}

#endif

// ---- Helpers for moving ----

// Moves the particles from the given index on, and closes the gaps left by any that die.
static void move_particles(wb_blaster_t* self, int first, float delta)
{
  int alive = first;
  for (int i = first; i < self->count; ++i)
  {
    wb_particle_t particle = self->particles[i];
    move_particle(self, &particle, delta);
    if (particle.life > 0) self->particles[alive++] = particle;
  }
  self->count = alive;
}

static void move_particle(wb_blaster_t* self, wb_particle_t* particle, float delta)
{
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

static void bounce_off_floor(wb_blaster_t* self, wb_particle_t* particle)
{
  const wb_blaster_settings_t* settings = &self->settings;
  wb_point_t normal = settings->floor_normal;
  float length = sqrtf(normal.x * normal.x + normal.y * normal.y);
  if (length == 0) return;
  normal.x /= length;
  normal.y /= length;

  wb_point_t from_floor = wb_point(particle->position.x - settings->floor_position.x,
                                   particle->position.y - settings->floor_position.y);
  float height = dot(from_floor, normal);
  if (height >= 0) return;
  // Averaging two random numbers makes the weakest and strongest bounces rare.
  float roughness = settings->floor_roughness;
  float loss = roughness * (random_between(self, 0, 1) + random_between(self, 0, 1)) / 2;
  float bounciness = settings->floor_bounciness * (1 - loss);

  // Mirror the part of the fall that went through the floor.
  float rebound = 1 + bounciness;
  push(&particle->position, normal, -rebound * height);

  float climb = dot(particle->velocity, normal);
  if (climb < 0)
  {
    push(&particle->velocity, normal, -rebound * climb);
    wb_point_t along_floor = wb_point(normal.y, -normal.x);
    push(&particle->velocity, along_floor, random_between(self, -roughness, roughness) * bounciness * -climb);
  }
  particle->immortal = false;
}

// From 1 at launch down to 0.
static float youth(const wb_blaster_t* self, const wb_particle_t* particle)
{
  float left = particle->launch_life > 0 ? particle->life / particle->launch_life : 0;
  return self->settings.ease_out ? sinf(left * (float)M_PI / 2) : left;
}

static wb_particle_t fire(wb_blaster_t* self, const wb_cannon_t* cannon)
{
  // Take the random numbers in this order, or effects will not look the same as before.
  float spray = random_between(self, -0.5f, 0.5f) * cannon->spray_angle;
  float kick_angle = random_between(self, 0, 2 * (float)M_PI);
  float kick = random_between(self, 0, cannon->scatter);
  float life = random_between(self, 0.9f, 1.0f) * self->settings.life;
  float across = random_between(self, -0.5f, 0.5f) * cannon->spray_source.width;
  float up = random_between(self, -0.5f, 0.5f) * cannon->spray_source.height;

  float size = cannon->size * self->settings.size_scale;
  wb_particle_t particle = {.position = {cannon->position.x + across, cannon->position.y + up},
                            .velocity = turned(cannon->velocity, spray),
                            .size = size,
                            .launch_size = size,
                            .life = life,
                            .launch_life = life,
                            .colour = cannon->colour,
                            .immortal = cannon->immortal};
  push(&particle.velocity, wb_point(cosf(kick_angle), sinf(kick_angle)), kick);
  return particle;
}

// Counterclockwise, in radians.
static wb_point_t turned(wb_point_t direction, float angle)
{
  float c = cosf(angle), s = sinf(angle);
  return wb_point(direction.x * c - direction.y * s, direction.x * s + direction.y * c);
}

// How far a reaches in the direction of b, which must be one unit long.
static float dot(wb_point_t a, wb_point_t b)
{
  return a.x * b.x + a.y * b.y;
}

static void push(wb_point_t* point, wb_point_t direction, float distance)
{
  point->x += distance * direction.x;
  point->y += distance * direction.y;
}

// Each blaster has its own xorshift generator, so effects repeat exactly after
// a reset and never disturb the game's random numbers.
static float random_between(wb_blaster_t* self, float low, float high)
{
  uint32_t x = self->random_state;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  self->random_state = x;
  return low + (high - low) * (float)(x >> 8) / (1 << 24);
}

// ---- Helpers for stamps ----

// Cells are as close to square as the rectangle allows. Zero if there is
// nothing to draw.
static grid_t grid_for(wb_rect_t rect, int resolution)
{
  float longer = fmaxf(rect.size.width, rect.size.height);
  if (!(rect.size.width > 0 && rect.size.height > 0) || !isfinite(longer)) return (grid_t){0};
  if (resolution < 1 || resolution > 1024) return (grid_t){0};
  return (grid_t){(int)fmaxf(roundf(resolution * rect.size.width / longer), 1),
                  (int)fmaxf(roundf(resolution * rect.size.height / longer), 1)};
}

// Adds the cannon for one cell, aimed away from the centre of the blast.
static int add_cell(wb_blaster_t* self, wb_rect_t rect, grid_t grid, int column, int row, wb_colour_t colour,
                    wb_burst_t burst)
{
  float across = (column + 0.5f) / grid.columns, up = (row + 0.5f) / grid.rows;
  float x = 2 * (across - burst.centre.x), y = 2 * (up - burst.centre.y);
  float speed = burst.speed * (fabsf(x) + fabsf(y));
  return wb_blaster_add_cannon(
      self, (wb_cannon_t){
                .position = {rect.origin.x + across * rect.size.width, rect.origin.y + up * rect.size.height},
                .velocity = {x * speed, y * speed},
                .scatter = burst.speed * self->settings.burst_scatter,
                .colour = colour,
                .size = fmaxf(rect.size.width / grid.columns, rect.size.height / grid.rows)});
}
