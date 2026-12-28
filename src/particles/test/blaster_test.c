#include "unity.h"
#include <withbones/blaster.h>
#include <math.h>

// What cannons fire, how particles move and age, and how pictures become stamps.

static wb_blaster_t* blaster;
static wb_blaster_settings_t* settings;

void setUp(void)
{
  blaster = wb_blaster_alloc(64);
  TEST_ASSERT_NOT_NULL(blaster);
  settings = wb_blaster_settings(blaster);
  settings->life = 100;
  settings->shrink = false;
  settings->burst_scatter = 0;
  settings->floor_roughness = 0;
}

void tearDown(void)
{
  blaster = wb_blaster_free(blaster);
  TEST_ASSERT_NULL(blaster);
}

static wb_particle_t* particle(int index)
{
  TEST_ASSERT_LESS_THAN_INT(wb_blaster_particle_count(blaster), index);
  return &wb_blaster_particles(blaster)[index];
}

static wb_particle_t* launch_one(float x, float y, float dx, float dy)
{
  wb_cannon_t cannon = {
      .position = {x, y}, .velocity = {dx, dy}, .colour = {1, 0.5f, 0.25f, 0.5f}, .size = 2};
  wb_blaster_remove_cannons(blaster);
  TEST_ASSERT_EQUAL_INT(1, wb_blaster_add_cannon(blaster, cannon));
  TEST_ASSERT_EQUAL_INT(1, wb_blaster_launch(blaster));
  return particle(wb_blaster_particle_count(blaster) - 1);
}

static void assert_point(float x, float y, wb_point_t actual)
{
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, x, actual.x);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, y, actual.y);
}

static void test_invalid_capacity_is_rejected(void)
{
  TEST_ASSERT_NULL(wb_blaster_alloc(0));
  TEST_ASSERT_NULL(wb_blaster_alloc(-1));
  TEST_ASSERT_NULL(wb_blaster_free(NULL));
}

static void test_launch_copies_the_cannon(void)
{
  settings->size_scale = 1.5f;
  wb_particle_t* shot = launch_one(1, 2, 3, 4);
  assert_point(1, 2, shot->position);
  assert_point(3, 4, shot->velocity);
  const float colour[] = {1, 0.5f, 0.25f, 0.5f};
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(colour, &shot->colour, 4);
  TEST_ASSERT_EQUAL_FLOAT(3, shot->size);
  TEST_ASSERT_TRUE(shot->life >= 90 && shot->life <= 100);
}

static void test_path_is_the_same_at_any_frame_rate(void)
{
  settings->gravity.y = -10;
  launch_one(0, 0, 3, 20);
  wb_blaster_advance_time(blaster, 2);
  assert_point(6, 20, particle(0)->position);
  assert_point(3, 0, particle(0)->velocity);

  wb_blaster_remove_cannons(blaster);
  launch_one(0, 0, 3, 20);
  for (int i = 0; i < 128; i++)
    wb_blaster_advance_time(blaster, 2 / 128.0f);
  assert_point(6, 20, particle(1)->position);
}

static void test_invalid_time_steps_are_ignored(void)
{
  launch_one(1, 1, 1, 1);
  wb_blaster_advance_time(blaster, 0);
  wb_blaster_advance_time(blaster, -1);
  wb_blaster_advance_time(blaster, NAN);
  wb_blaster_advance_time(blaster, INFINITY);
  assert_point(1, 1, particle(0)->position);
}

static void test_dead_particles_leave_the_others_in_order(void)
{
  for (int i = 0; i < 4; i++)
    launch_one(i, 0, 0, 0);
  particle(0)->life = particle(2)->life = 0.5f;
  wb_blaster_advance_time(blaster, 1);
  TEST_ASSERT_EQUAL_INT(2, wb_blaster_particle_count(blaster));
  assert_point(1, 0, particle(0)->position);
  assert_point(3, 0, particle(1)->position);
}

static void test_launch_stops_at_capacity(void)
{
  for (int i = 0; i < 40; i++)
    wb_blaster_add_cannon(blaster, (wb_cannon_t){.size = 1});
  TEST_ASSERT_EQUAL_INT(40, wb_blaster_launch(blaster));
  TEST_ASSERT_EQUAL_INT(24, wb_blaster_launch(blaster));
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_launch(blaster));
  TEST_ASSERT_EQUAL_INT(64, wb_blaster_particle_count(blaster));
}

static void test_automatic_launches_are_evenly_spaced(void)
{
  wb_blaster_add_cannon(blaster, (wb_cannon_t){.velocity = {8, 0}});
  settings->launches_per_second = 4;
  wb_blaster_advance_time(blaster, 0.125f);
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_particle_count(blaster));
  wb_blaster_advance_time(blaster, 0.75f);
  TEST_ASSERT_EQUAL_INT(3, wb_blaster_particle_count(blaster));
  for (int i = 0; i < 3; i++)
    assert_point(5 - 2 * i, 0, particle(i)->position);
}

static void test_spray_stays_inside_its_box_and_cone(void)
{
  wb_cannon_t cannon = {.position = {10, 20}, .velocity = {0, 5}, .spray_angle = 1, .spray_source = {4, 2}};
  wb_blaster_add_cannon(blaster, cannon);
  float widest = 0;
  for (int i = 0; i < 64; i++)
  {
    wb_blaster_launch(blaster);
    wb_particle_t* shot = particle(i);
    TEST_ASSERT_FLOAT_WITHIN(2, 10, shot->position.x);
    TEST_ASSERT_FLOAT_WITHIN(1, 20, shot->position.y);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5, hypotf(shot->velocity.x, shot->velocity.y));
    float angle = fabsf(atan2f(shot->velocity.x, shot->velocity.y));
    TEST_ASSERT_TRUE(angle <= 0.5001f);
    widest = fmaxf(widest, angle);
  }
  TEST_ASSERT_TRUE(widest > 0.4f);
}

static void test_reset_repeats_the_same_effect(void)
{
  wb_cannon_t cannon = {.velocity = {1, 1}, .spray_angle = 2, .spray_source = {9, 9}};
  wb_blaster_add_cannon(blaster, cannon);
  wb_blaster_launch(blaster);
  wb_particle_t first = *particle(0);

  wb_blaster_reset(blaster);
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_particle_count(blaster));
  wb_blaster_launch(blaster);
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_particle_count(blaster));
  TEST_ASSERT_TRUE(settings->shrink);
  wb_blaster_add_cannon(blaster, cannon);
  wb_blaster_launch(blaster);
  assert_point(first.position.x, first.position.y, particle(0)->position);
  assert_point(first.velocity.x, first.velocity.y, particle(0)->velocity);
}

static void test_flat_floor_reverses_and_slows_a_fall(void)
{
  settings->floor_position.y = 1;
  settings->floor_normal.y = 1;
  launch_one(0, 3, 1, -4);
  wb_blaster_advance_time(blaster, 1);
  assert_point(1, 2, particle(0)->position);
  assert_point(1, 2, particle(0)->velocity);
}

static void test_sloped_floor_reflects_along_its_normal(void)
{
  settings->floor_normal = wb_point(3, 3);
  settings->floor_bounciness = 1;
  launch_one(0, 1, 0, -2);
  wb_blaster_advance_time(blaster, 1);
  assert_point(1, 0, particle(0)->position);
  assert_point(2, 0, particle(0)->velocity);
}

static void test_rough_floor_varies_each_bounce_within_limits(void)
{
  wb_blaster_reset(blaster);
  TEST_ASSERT_TRUE(settings->floor_roughness > 0);
  settings->life = 100;
  settings->floor_roughness = 0.5f;
  settings->floor_normal.y = 1;
  for (int i = 0; i < 64; i++)
    launch_one(0, 1, 0, -10);
  wb_blaster_advance_time(blaster, 0.2f);
  float weakest = 10, strongest = 0, furthest_left = 0, furthest_right = 0;
  for (int i = 0; i < 64; i++)
  {
    wb_point_t rebound = particle(i)->velocity;
    weakest = fminf(weakest, rebound.y);
    strongest = fmaxf(strongest, rebound.y);
    furthest_left = fminf(furthest_left, rebound.x);
    furthest_right = fmaxf(furthest_right, rebound.x);
    TEST_ASSERT_TRUE(fabsf(rebound.x) <= rebound.y * 0.5001f);
    TEST_ASSERT_TRUE(particle(i)->position.y > 0);
  }
  TEST_ASSERT_TRUE(weakest >= 2.5f && weakest < 3.2f);
  TEST_ASSERT_TRUE(strongest <= 5 && strongest > 4.3f);
  TEST_ASSERT_TRUE(furthest_left < -1 && furthest_right > 1);
}

static void test_wall_works_as_a_floor(void)
{
  settings->floor_normal.x = -1;
  settings->floor_bounciness = 1;
  launch_one(-1, 0, 2, 1);
  wb_blaster_advance_time(blaster, 1);
  assert_point(-1, 1, particle(0)->position);
  assert_point(-2, 1, particle(0)->velocity);
}

static void test_rain_ages_only_after_landing(void)
{
  settings->life = 1;
  settings->floor_normal.y = 1;
  wb_blaster_add_rain(blaster, wb_point(-5, 10), wb_point(5, 10), 2);
  wb_blaster_launch(blaster);
  TEST_ASSERT_FLOAT_WITHIN(5, 0, particle(0)->position.x);
  for (int i = 0; i < 4; i++)
    wb_blaster_advance_time(blaster, 1);
  TEST_ASSERT_EQUAL_INT(1, wb_blaster_particle_count(blaster));
  TEST_ASSERT_TRUE(particle(0)->immortal);
  for (int i = 0; i < 3; i++)
    wb_blaster_advance_time(blaster, 1);
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_particle_count(blaster));
}

static void test_rain_falls_steadily_until_it_lands(void)
{
  settings->gravity.y = -10;
  settings->floor_normal.y = 1;
  wb_blaster_add_rain(blaster, wb_point(0, 8), wb_point(0, 8), 6);
  wb_blaster_launch(blaster);
  wb_blaster_advance_time(blaster, 1);
  assert_point(0, 2, particle(0)->position);
  assert_point(0, -6, particle(0)->velocity);
  wb_blaster_advance_time(blaster, 0.5f);
  assert_point(0, 3, particle(0)->velocity);
  wb_blaster_advance_time(blaster, 0.1f);
  assert_point(0, 2, particle(0)->velocity);
}

static void test_shrinking_is_even_or_eased(void)
{
  settings->shrink = true;
  launch_one(0, 0, 0, 0);
  particle(0)->launch_life = particle(0)->life = 2;
  wb_blaster_advance_time(blaster, 1);
  TEST_ASSERT_EQUAL_FLOAT(1, particle(0)->size);
  settings->ease_out = true;
  wb_blaster_advance_time(blaster, 0.0001f);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, sqrtf(2), particle(0)->size);
}

// Two pixels wide and one high: opaque red, then half-transparent green.
// clang-format off
static const unsigned char pair[] = {255, 0, 0, 255,  0, 255, 0, 51};
// clang-format on
static const wb_burst_t burst = {2, 10, {0.5f, 0.5f}};

static void test_image_becomes_one_coloured_cannon_per_cell(void)
{
  int added = wb_blaster_add_image(blaster, (wb_image_t){pair, 2, 1}, wb_rect(10, 20, 8, 4), burst);
  TEST_ASSERT_EQUAL_INT(2, added);
  wb_blaster_launch(blaster);
  const float red[] = {1, 0, 0, 1}, green[] = {0, 1, 0, 0.2f};
  assert_point(12, 22, particle(0)->position);
  assert_point(-2.5f, 0, particle(0)->velocity);
  TEST_ASSERT_EQUAL_FLOAT(4, particle(0)->size);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(red, &particle(0)->colour, 4);
  assert_point(16, 22, particle(1)->position);
  assert_point(2.5f, 0, particle(1)->velocity);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(green, &particle(1)->colour, 4);
}

static void test_image_top_row_is_drawn_at_the_top(void)
{
  wb_blaster_add_image(blaster, (wb_image_t){pair, 1, 2}, wb_rect(0, 0, 1, 2), burst);
  wb_blaster_launch(blaster);
  TEST_ASSERT_EQUAL_FLOAT(0.5f, particle(0)->position.y);
  TEST_ASSERT_EQUAL_FLOAT(1, particle(0)->colour.green);
  TEST_ASSERT_EQUAL_FLOAT(1.5f, particle(1)->position.y);
  TEST_ASSERT_EQUAL_FLOAT(1, particle(1)->colour.red);
}

static void test_burst_flies_away_from_its_centre(void)
{
  wb_burst_t from_below = {2, 10, {0.5f, 0}};
  wb_blaster_add_image(blaster, (wb_image_t){pair, 2, 1}, wb_rect(0, 0, 2, 1), from_below);
  wb_blaster_launch(blaster);
  assert_point(-7.5f, 15, particle(0)->velocity);
  assert_point(7.5f, 15, particle(1)->velocity);
}

static void test_burst_scatter_is_on_by_default_and_limited(void)
{
  wb_blaster_reset(blaster);
  TEST_ASSERT_TRUE(settings->burst_scatter > 0);
  settings->burst_scatter = 0.2f;
  const unsigned char red[] = {255, 0, 0, 255};
  wb_blaster_add_image(blaster, (wb_image_t){red, 1, 1}, wb_rect(0, 0, 1, 1),
                       (wb_burst_t){1, 10, {0.5f, 0.5f}});
  float furthest = 0;
  bool left = false, right = false, up = false, down = false;
  for (int i = 0; i < 64; i++)
  {
    wb_blaster_launch(blaster);
    wb_point_t kick = particle(i)->velocity;
    furthest = fmaxf(furthest, hypotf(kick.x, kick.y));
    left |= kick.x < 0;
    right |= kick.x > 0;
    down |= kick.y < 0;
    up |= kick.y > 0;
  }
  TEST_ASSERT_TRUE(furthest > 1.5f && furthest <= 2.0001f);
  TEST_ASSERT_TRUE(left && right && up && down);
}

static void test_invisible_pixels_and_bad_stamps_add_nothing(void)
{
  const unsigned char clear[] = {255, 255, 255, 0};
  wb_rect_t unit = wb_rect(0, 0, 1, 1);
  wb_burst_t none = {0, 1, {0, 0}}, huge = {100000, 1, {0, 0}};
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_add_image(blaster, (wb_image_t){clear, 1, 1}, unit, burst));
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_add_image(blaster, (wb_image_t){NULL, 1, 1}, unit, burst));
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_add_image(blaster, (wb_image_t){pair, 2, 1}, unit, none));
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_add_image(blaster, (wb_image_t){pair, 2, 1}, unit, huge));
  TEST_ASSERT_EQUAL_INT(0,
                        wb_blaster_add_image(blaster, (wb_image_t){pair, 2, 1}, wb_rect(0, 0, 0, 1), burst));
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_add_texture(blaster, NULL, unit, burst));
  wb_blaster_launch(blaster);
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_particle_count(blaster));
}

static void test_sprite_stamp_covers_the_drawn_pose(void)
{
  wb_sprite_t* sprite = wb_sprite_alloc();
  wb_burst_t fine = {4, 0, {0.5f, 0.5f}};
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_add_sprite(blaster, sprite, NULL, wb_point(0, 0), fine));

  // Reaches from 1 to 2, outside the unit square.
  wb_layer_t* layer = wb_sprite_add_layer(sprite, "body", NULL);
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(layer, i, 1 + i % 2, 1 + i / 2, WB_FOLLOW_MODE_INDEPENDENT);
  wb_sprite_set_scale(sprite, 8);
  TEST_ASSERT_EQUAL_INT(16, wb_blaster_add_sprite(blaster, sprite, NULL, wb_point(100, 200), fine));
  wb_sprite_free(sprite);

  wb_blaster_launch(blaster);
  assert_point(109, 209, particle(0)->position);
  assert_point(115, 215, particle(15)->position);
  TEST_ASSERT_EQUAL_FLOAT(2, particle(0)->size);
  const float white[] = {1, 1, 1, 1};
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(white, &particle(0)->colour, 4);
}

static void test_mesh_has_a_centred_square_per_particle(void)
{
  launch_one(5, 6, 0, 0);
  launch_one(0, 0, 0, 0);
  wb_mesh_t* mesh = wb_blaster_render_to_mesh(blaster);
  TEST_ASSERT_EQUAL_INT(12, wb_mesh_vertex_count(mesh));
  // clang-format off
  const float square[] = {4, 5, 0,  6, 5, 0,  4, 7, 0,  4, 7, 0,  6, 5, 0,  6, 7, 0};
  // clang-format on
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(square, wb_mesh_get_positions(mesh), 18);
}

static void test_fading_makes_particles_transparent(void)
{
  settings->fade = true;
  launch_one(0.5f, 0.5f, 0, 0);
  particle(0)->launch_life = particle(0)->life = 2;
  wb_blaster_advance_time(blaster, 1);
  float pixel[4];
  wb_mesh_render_rect_to_data(wb_blaster_render_to_mesh(blaster), wb_rect(0, 0, 1, 1), pixel, wb_size(1, 1),
                              (wb_image_t){0});
  const float expected[] = {0.25f, 0.125f, 0.0625f, 0.25f};
  TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-5f, expected, pixel, 4);
}

static void test_gravity_pulls_sideways_too(void)
{
  settings->gravity = wb_point(4, -10);
  launch_one(0, 0, 3, 20);
  wb_blaster_advance_time(blaster, 2);
  assert_point(14, 20, particle(0)->position);
  assert_point(11, 0, particle(0)->velocity);
  TEST_ASSERT_EQUAL_FLOAT(2, particle(0)->size);
}

static void test_spray_is_centred_on_the_cannons_direction(void)
{
  wb_blaster_add_cannon(blaster, (wb_cannon_t){.velocity = {3, 4}, .spray_angle = 1});
  float furthest_left = 0, furthest_right = 0;
  for (int i = 0; i < 64; i++)
  {
    wb_blaster_launch(blaster);
    wb_point_t velocity = particle(i)->velocity;
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5, hypotf(velocity.x, velocity.y));
    float angle = atan2f(velocity.y, velocity.x) - atan2f(4, 3);
    furthest_left = fmaxf(furthest_left, angle);
    furthest_right = fminf(furthest_right, angle);
  }
  TEST_ASSERT_TRUE(furthest_left > 0.4f && furthest_left < 0.5001f);
  TEST_ASSERT_TRUE(furthest_right < -0.4f && furthest_right > -0.5001f);
}

static void test_floor_only_stops_what_reaches_it(void)
{
  settings->floor_position = wb_point(2, 0);
  settings->floor_normal.x = 1;
  launch_one(3.5f, 0, -1, 0);
  wb_blaster_advance_time(blaster, 1);
  assert_point(-1, 0, particle(0)->velocity);
  wb_blaster_advance_time(blaster, 1);
  // It went half a unit past the floor, and comes back at half the speed.
  assert_point(2.25f, 0, particle(0)->position);
  assert_point(0.5f, 0, particle(0)->velocity);
}

// The rough bounces lean along the slope, never into it.
static void test_rough_slope_bounces_away_from_itself(void)
{
  settings->floor_roughness = 0.5f;
  settings->floor_normal = wb_point(3, 4);
  for (int i = 0; i < 64; i++)
    launch_one(0.6f, 0.8f, -6, -8);
  wb_blaster_advance_time(blaster, 0.2f);
  for (int i = 0; i < 64; i++)
  {
    wb_point_t rebound = particle(i)->velocity;
    float away = 0.6f * rebound.x + 0.8f * rebound.y, along = 0.8f * rebound.x - 0.6f * rebound.y;
    TEST_ASSERT_TRUE(away >= 2.499f && away <= 5.001f);
    TEST_ASSERT_TRUE(fabsf(along) <= away * 0.5001f);
  }
}

static void test_rain_falls_from_the_whole_line(void)
{
  wb_blaster_add_rain(blaster, wb_point(20, 8), wb_point(10, 6), 1);
  float left = 20, right = 10, bottom = 8, top = 6;
  for (int i = 0; i < 64; i++)
  {
    wb_blaster_launch(blaster);
    wb_point_t position = particle(i)->position;
    left = fminf(left, position.x);
    right = fmaxf(right, position.x);
    bottom = fminf(bottom, position.y);
    top = fmaxf(top, position.y);
  }
  TEST_ASSERT_TRUE(left >= 10 && left < 11 && right > 19 && right <= 20);
  TEST_ASSERT_TRUE(bottom >= 6 && bottom < 6.2f && top > 7.8f && top <= 8);
}

static void test_automatic_launches_can_be_slow_and_paused(void)
{
  wb_blaster_add_cannon(blaster, (wb_cannon_t){0});
  settings->launches_per_second = 0.5f;
  wb_blaster_advance_time(blaster, 1.5f);
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_particle_count(blaster));
  wb_blaster_advance_time(blaster, 1);
  TEST_ASSERT_EQUAL_INT(1, wb_blaster_particle_count(blaster));
  wb_blaster_advance_time(blaster, 1);
  TEST_ASSERT_EQUAL_INT(1, wb_blaster_particle_count(blaster));

  settings->launches_per_second = 0;
  wb_blaster_advance_time(blaster, 10);
  settings->launches_per_second = 0.5f;
  wb_blaster_advance_time(blaster, 1.5f);
  TEST_ASSERT_EQUAL_INT(1, wb_blaster_particle_count(blaster));
}

static void test_particles_last_exactly_their_life(void)
{
  settings->shrink = true;
  launch_one(0, 0, 0, 0);
  particle(0)->launch_life = particle(0)->life = 1;
  wb_blaster_advance_time(blaster, 0.5f);
  TEST_ASSERT_EQUAL_FLOAT(1, particle(0)->size);
  wb_blaster_advance_time(blaster, 0.5f);
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_particle_count(blaster));
}

// Four different colours, so that none can swap places.
// clang-format off
static const unsigned char four[] = {255, 0, 0, 255,  0, 255, 0, 255,
                                     0, 0, 255, 255,  255, 255, 0, 255};
// clang-format on

static void assert_four_pieces_in_place(int first)
{
  TEST_ASSERT_EQUAL_INT(4, wb_blaster_launch(blaster));
  for (int i = first; i < first + 4; i++)
  {
    const wb_particle_t* piece = particle(i);
    int column = (int)piece->position.x, row = 1 - (int)piece->position.y;
    for (int j = 0; j < 4; j++)
      TEST_ASSERT_EQUAL_FLOAT(four[4 * (2 * row + column) + j] / 255.0f, (&piece->colour.red)[j]);
  }
}

static void test_every_pixel_lands_in_its_place(void)
{
  const wb_image_t image = {four, 2, 2};
  const wb_rect_t rect = wb_rect(0, 0, 2, 2);
  wb_blaster_add_image(blaster, image, rect, burst);
  assert_four_pieces_in_place(0);

  wb_mesh_t* mesh = wb_mesh_alloc();
  wb_mesh_add_rect(mesh, rect, (wb_colour_t){1, 1, 1, 1});
  wb_blaster_remove_cannons(blaster);
  wb_blaster_add_mesh(blaster, mesh, image, wb_point(0, 0), burst);
  wb_mesh_free(mesh);
  assert_four_pieces_in_place(4);
}

static void test_each_stamp_reports_only_its_own_cannons(void)
{
  const wb_image_t image = {pair, 2, 1};
  wb_rect_t rect = wb_rect(0, 0, 2, 1);
  wb_mesh_t* mesh = wb_mesh_alloc();
  wb_mesh_add_rect(mesh, rect, (wb_colour_t){1, 1, 1, 1});
  for (int i = 0; i < 2; i++)
  {
    TEST_ASSERT_EQUAL_INT(2, wb_blaster_add_image(blaster, image, rect, burst));
    TEST_ASSERT_EQUAL_INT(2, wb_blaster_add_mesh(blaster, mesh, image, wb_point(0, 0), burst));
  }
  wb_mesh_free(mesh);
}

static void test_mesh_stamp_keeps_colours_that_are_see_through(void)
{
  const wb_colour_t faded = {0.8f, 0.4f, 0.2f, 0.5f};
  wb_mesh_t* mesh = wb_mesh_alloc();
  wb_mesh_add_rect(mesh, wb_rect(0, 0, 2, 2), faded);
  TEST_ASSERT_EQUAL_INT(4, wb_blaster_add_mesh(blaster, mesh, (wb_image_t){0}, wb_point(0, 0), burst));
  wb_mesh_free(mesh);
  wb_blaster_launch(blaster);
  for (int i = 0; i < 4; i++)
    TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-5f, &faded, &particle(i)->colour, 4);
}

static void test_pieces_cover_cells_that_are_not_square(void)
{
  const unsigned char solid[] = {255, 255, 255, 255};
  TEST_ASSERT_EQUAL_INT(1, wb_blaster_add_image(blaster, (wb_image_t){solid, 1, 1}, wb_rect(0, 0, 4, 3),
                                                (wb_burst_t){.resolution = 1}));
  wb_blaster_launch(blaster);
  TEST_ASSERT_EQUAL_FLOAT(4, particle(0)->size);
}

static void test_images_without_a_size_add_nothing(void)
{
  const wb_rect_t unit = wb_rect(0, 0, 1, 1);
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_add_image(blaster, (wb_image_t){pair, 0, 1}, unit, burst));
  TEST_ASSERT_EQUAL_INT(0, wb_blaster_add_image(blaster, (wb_image_t){pair, 1, 0}, unit, burst));
  TEST_ASSERT_EQUAL_INT(0,
                        wb_blaster_add_image(blaster, (wb_image_t){pair, 2, 1}, wb_rect(0, 0, 1, 0), burst));
}

static void test_floor_lets_particles_climb_out(void)
{
  settings->floor_normal.y = 1;
  launch_one(0, -2, 0, 0.5f);
  wb_blaster_advance_time(blaster, 1);
  assert_point(0, 0.5f, particle(0)->velocity);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_invalid_capacity_is_rejected);
  RUN_TEST(test_launch_copies_the_cannon);
  RUN_TEST(test_path_is_the_same_at_any_frame_rate);
  RUN_TEST(test_invalid_time_steps_are_ignored);
  RUN_TEST(test_dead_particles_leave_the_others_in_order);
  RUN_TEST(test_launch_stops_at_capacity);
  RUN_TEST(test_automatic_launches_are_evenly_spaced);
  RUN_TEST(test_spray_stays_inside_its_box_and_cone);
  RUN_TEST(test_reset_repeats_the_same_effect);
  RUN_TEST(test_flat_floor_reverses_and_slows_a_fall);
  RUN_TEST(test_sloped_floor_reflects_along_its_normal);
  RUN_TEST(test_rough_floor_varies_each_bounce_within_limits);
  RUN_TEST(test_wall_works_as_a_floor);
  RUN_TEST(test_rain_ages_only_after_landing);
  RUN_TEST(test_rain_falls_steadily_until_it_lands);
  RUN_TEST(test_shrinking_is_even_or_eased);
  RUN_TEST(test_image_becomes_one_coloured_cannon_per_cell);
  RUN_TEST(test_image_top_row_is_drawn_at_the_top);
  RUN_TEST(test_burst_flies_away_from_its_centre);
  RUN_TEST(test_burst_scatter_is_on_by_default_and_limited);
  RUN_TEST(test_invisible_pixels_and_bad_stamps_add_nothing);
  RUN_TEST(test_sprite_stamp_covers_the_drawn_pose);
  RUN_TEST(test_mesh_has_a_centred_square_per_particle);
  RUN_TEST(test_fading_makes_particles_transparent);
  RUN_TEST(test_gravity_pulls_sideways_too);
  RUN_TEST(test_spray_is_centred_on_the_cannons_direction);
  RUN_TEST(test_floor_only_stops_what_reaches_it);
  RUN_TEST(test_rough_slope_bounces_away_from_itself);
  RUN_TEST(test_rain_falls_from_the_whole_line);
  RUN_TEST(test_automatic_launches_can_be_slow_and_paused);
  RUN_TEST(test_particles_last_exactly_their_life);
  RUN_TEST(test_every_pixel_lands_in_its_place);
  RUN_TEST(test_each_stamp_reports_only_its_own_cannons);
  RUN_TEST(test_mesh_stamp_keeps_colours_that_are_see_through);
  RUN_TEST(test_pieces_cover_cells_that_are_not_square);
  RUN_TEST(test_images_without_a_size_add_nothing);
  RUN_TEST(test_floor_lets_particles_climb_out);
  return UNITY_END();
}
