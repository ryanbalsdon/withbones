#include "unity.h"
#include <withbones/collision.h>
#include <math.h>

// Particles, sprites and textures that touch, just miss, or bounce off each other.

static wb_blaster_t *drops, *wall;
static wb_sprite_t *left, *right;

void setUp(void)
{
  drops = wb_blaster_alloc(8);
  wall = wb_blaster_alloc(8);
  left = wb_sprite_alloc();
  right = wb_sprite_alloc();
  TEST_ASSERT_NOT_NULL(drops);
  TEST_ASSERT_NOT_NULL(wall);
  TEST_ASSERT_NOT_NULL(left);
  TEST_ASSERT_NOT_NULL(right);
}

void tearDown(void)
{
  drops = wb_blaster_free(drops);
  wall = wb_blaster_free(wall);
  left = wb_sprite_free(left);
  right = wb_sprite_free(right);
}

static wb_particle_t* add(wb_blaster_t* blaster, float x, float y, float dx, float dy)
{
  int index = wb_blaster_particle_count(blaster);
  wb_blaster_remove_cannons(blaster);
  wb_blaster_add_cannon(blaster,
                        (wb_cannon_t){.position = {x, y}, .velocity = {dx, dy}, .size = 2, .immortal = true});
  TEST_ASSERT_EQUAL_INT(1, wb_blaster_launch(blaster));
  return &wb_blaster_particles(blaster)[index];
}

static wb_matrix_t place(float x, float y, float scale, float degrees)
{
  wb_matrix_t matrix = wb_matrix_identity();
  wb_matrix_transform(&matrix, wb_vertex_xy(x, y), wb_vertex_xy(0, 0), wb_vertex_xy(scale, scale),
                      wb_vertex_z(degrees));
  return matrix;
}

static void add_triangle(wb_sprite_t* sprite, float x0, float y0, float x1, float y1, float x2, float y2)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, "body", NULL);
  TEST_ASSERT_NOT_NULL(layer);
  const float corners[4][2] = {{x0, y0}, {x1, y1}, {x2, y2}, {x2, y2}};
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(layer, i, corners[i][0], corners[i][1]);
}

static void assert_point(float x, float y, wb_point_t actual)
{
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, x, actual.x);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, y, actual.y);
}

static void test_particles_touch_as_circles(void)
{
  add(drops, 0, 0, 0, 0);
  // The corners of the squares overlap here but the circles do not.
  add(wall, 1.5f, 1.5f, 0, 0);
  TEST_ASSERT_FALSE(wb_collision_between_particles(NULL, drops, NULL, wall, NULL));
  // These overlap slightly. Circles that only just touch, such as at (1.2, 1.6), can go either way,
  // because some processors, such as Apple's, round x * x + y * y once instead of twice.
  add(wall, 1.1f, 1.6f, 0, 0);
  TEST_ASSERT_TRUE(wb_collision_between_particles(NULL, drops, NULL, wall, NULL));
}

static void test_collision_reports_where_and_which(void)
{
  wb_collision_t collision = {.point = {-1, -1}};
  add(drops, 50, 0, 0, 0);
  add(wall, 0, 0, 0, 0);
  TEST_ASSERT_FALSE(wb_collision_between_particles(&collision, drops, NULL, wall, NULL));
  assert_point(-1, -1, collision.point);
  add(drops, 1, 1, 7, 0);
  TEST_ASSERT_TRUE(wb_collision_between_particles(&collision, drops, NULL, wall, NULL));
  assert_point(0.5f, 0.5f, collision.point);
  TEST_ASSERT_EQUAL_FLOAT(7, collision.a.velocity.x);
  assert_point(0, 0, collision.b.position);
}

static void test_empty_blasters_never_collide(void)
{
  TEST_ASSERT_FALSE(wb_collision_between_particles(NULL, drops, NULL, wall, NULL));
  add(drops, 0, 0, 0, 0);
  TEST_ASSERT_FALSE(wb_collision_between_particles(NULL, drops, NULL, wall, NULL));
  TEST_ASSERT_FALSE(wb_collision_between_particles(NULL, wall, NULL, drops, NULL));
}

static void test_placement_moves_turns_and_scales(void)
{
  add(drops, 4, 0, 0, 0);
  add(wall, 0, 0, 0, 0);
  wb_matrix_t quarter_turn = place(0, -4, 1, 90), triple = place(0, 0, 3, 90);
  wb_collision_t collision;
  TEST_ASSERT_TRUE(wb_collision_between_particles(&collision, drops, &quarter_turn, wall, NULL));
  assert_point(0, 0, collision.point);
  TEST_ASSERT_TRUE(wb_collision_between_particles(NULL, drops, NULL, wall, &triple));
}

static void test_bounce_reflects_and_ends_immortality(void)
{
  wb_particle_t* drop = add(drops, 0, 1.5f, 3, -4);
  add(wall, 0, 0, 0, 0);
  wb_bounce_t half = {.bounciness = 0.5f};
  TEST_ASSERT_EQUAL_INT(1, wb_collision_bounce_off_particles(drops, NULL, wall, NULL, half));
  assert_point(3, 2, drop->velocity);
  TEST_ASSERT_TRUE(drop->immortal);

  drop->velocity.y = -4;
  half.end_immortality = true;
  wb_collision_bounce_off_particles(drops, NULL, wall, NULL, half);
  TEST_ASSERT_FALSE(drop->immortal);
}

static void test_bounce_ignores_particles_leaving_or_apart(void)
{
  wb_particle_t* leaving = add(drops, 0, 1.5f, 0, 4);
  wb_particle_t* apart = add(drops, 0, 9, 0, -4);
  add(wall, 0, 0, 0, 0);
  TEST_ASSERT_EQUAL_INT(0, wb_collision_bounce_off_particles(drops, NULL, wall, NULL, (wb_bounce_t){1}));
  assert_point(0, 4, leaving->velocity);
  assert_point(0, -4, apart->velocity);
}

static void test_surface_of_many_particles_acts_as_one(void)
{
  wb_particle_t* drop = add(drops, 0, 1, 2, -4);
  for (int x = -2; x <= 2; x++)
    add(wall, x, 0, 0, 0);
  TEST_ASSERT_EQUAL_INT(1, wb_collision_bounce_off_particles(drops, NULL, wall, NULL, (wb_bounce_t){1}));
  assert_point(2, 4, drop->velocity);
}

static void test_particles_deep_inside_pass_through(void)
{
  wb_particle_t* drop = add(drops, 0, 0, 0, -4);
  for (int i = 0; i < 4; i++)
    add(wall, i % 2 - 0.5f, i / 2 - 0.5f, 0, 0);
  TEST_ASSERT_EQUAL_INT(0, wb_collision_bounce_off_particles(drops, NULL, wall, NULL, (wb_bounce_t){1}));
  assert_point(0, -4, drop->velocity);
}

static void test_small_particles_only_bounce_near_the_surface(void)
{
  // A solid 40 by 40 block, stamped into cells 2 wide.
  const unsigned char solid[] = {255, 255, 255, 255};
  wb_blaster_t* block = wb_blaster_alloc(400);
  wb_blaster_add_image(block, (wb_image_t){solid, 1, 1}, wb_rect(0, 0, 40, 40),
                       (wb_burst_t){.resolution = 20});
  TEST_ASSERT_EQUAL_INT(400, wb_blaster_launch(block));
  wb_particle_t* drop = add(drops, 0, 0, 0, 0);
  drop->size = 1;
  for (float x = 10; x < 30; x += 0.37f)
  {
    for (float y = 8; y < 45; y += 0.25f)
    {
      drop->position = wb_point(x, y);
      drop->velocity = wb_point(0, -4);
      int bounced = wb_collision_bounce_off_particles(drops, NULL, block, NULL, (wb_bounce_t){1});
      if (y > 38.5f && y < 40)
      {
        TEST_ASSERT_EQUAL_INT(1, bounced);
        TEST_ASSERT_FLOAT_WITHIN(0.5f, 4, drop->velocity.y);
      }
      if (y < 34 || y > 41) TEST_ASSERT_EQUAL_INT(0, bounced);
    }
  }
  wb_blaster_free(block);
}

static void test_only_up_splashes_off_a_side(void)
{
  wb_particle_t* drop = add(drops, 1.2f, 1.2f, 1, -4);
  add(wall, 0, 0, 0, 0);
  wb_bounce_t splash = {.bounciness = 0.25f, .only_up = true};
  TEST_ASSERT_EQUAL_INT(1, wb_collision_bounce_off_particles(drops, NULL, wall, NULL, splash));
  assert_point(1, 1, drop->velocity);
}

static void test_moving_obstacle_pushes_particles(void)
{
  wb_particle_t* drop = add(drops, 1.5f, 0, 0, 0);
  add(wall, 0, 0, 0, 0);
  wb_bounce_t shove = {.bounciness = 1, .obstacle_velocity = {5, 0}};
  TEST_ASSERT_EQUAL_INT(1, wb_collision_bounce_off_particles(drops, NULL, wall, NULL, shove));
  assert_point(10, 0, drop->velocity);
}

static void test_bounce_uses_the_drawn_direction(void)
{
  // Turned a quarter and doubled, moving along +x is drawn as moving up.
  wb_particle_t* drop = add(drops, 0, 0, 3, 1);
  wb_matrix_t turned = place(0, 0, 2, 90);
  add(wall, 0, 2, 0, 0);
  TEST_ASSERT_EQUAL_INT(1, wb_collision_bounce_off_particles(drops, &turned, wall, NULL, (wb_bounce_t){1}));
  assert_point(-3, 1, drop->velocity);

  wb_matrix_t flat = place(0, 0, 0, 0);
  TEST_ASSERT_EQUAL_INT(0, wb_collision_bounce_off_particles(drops, &flat, wall, NULL, (wb_bounce_t){1}));
}

static void test_sprites_collide_by_shape_not_bounds(void)
{
  // Two triangles facing each other across a diagonal gap in the same square.
  add_triangle(left, 0, 0, 0.7f, 0, 0, 0.7f);
  add_triangle(right, 1, 1, 0.3f, 1, 1, 0.3f);
  TEST_ASSERT_FALSE(wb_collision_between_sprites(NULL, left, NULL, NULL, right, NULL, NULL));

  wb_matrix_t closer = place(0.35f, 0.35f, 1, 0);
  wb_collision_t collision;
  TEST_ASSERT_TRUE(wb_collision_between_sprites(&collision, left, NULL, &closer, right, NULL, NULL));
  TEST_ASSERT_FLOAT_WITHIN(0.15f, 1.35f, collision.point.x + collision.point.y);

  wb_matrix_t away = place(5, 0, 1, 0);
  TEST_ASSERT_FALSE(wb_collision_between_sprites(NULL, left, NULL, &away, right, NULL, NULL));
}

static void test_sprite_collides_with_itself_and_empty_sprite_with_nothing(void)
{
  add_triangle(left, 0, 0, 1, 0, 0, 1);
  TEST_ASSERT_TRUE(wb_collision_between_sprites(NULL, left, NULL, NULL, left, NULL, NULL));
  TEST_ASSERT_FALSE(wb_collision_between_sprites(NULL, left, NULL, NULL, right, NULL, NULL));
}

static void test_particles_bounce_off_the_top_of_a_sprite(void)
{
  for (int i = 0; i < 4; i++)
  {
    wb_layer_t* layer = i ? wb_sprite_get_layer(left, "box") : wb_sprite_add_layer(left, "box", NULL);
    wb_layer_set_vertex(layer, i, i % 2, i / 2);
  }
  wb_sprite_set_scale(left, 40);
  wb_particle_t* drop = add(drops, 20, 40.5f, 2, -6);
  wb_particle_t* miss = add(drops, 20, 60, 0, -6);
  TEST_ASSERT_EQUAL_INT(1,
                        wb_collision_bounce_off_sprite(drops, NULL, left, NULL, NULL, (wb_bounce_t){0.5f}));
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 2, drop->velocity.x);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 3, drop->velocity.y);
  assert_point(0, -6, miss->velocity);
}

static void test_rising_obstacle_lifts_particles(void)
{
  wb_particle_t* drop = add(drops, 0, 1.5f, 0, 0);
  add(wall, 0, 0, 0, 0);
  wb_bounce_t lift = {.bounciness = 0, .obstacle_velocity = {0, 5}};
  TEST_ASSERT_EQUAL_INT(1, wb_collision_bounce_off_particles(drops, NULL, wall, NULL, lift));
  assert_point(0, 5, drop->velocity);
}

static void test_particles_that_are_not_approaching_are_left_alone(void)
{
  add(drops, 0, 1.5f, 0, 0);
  add(drops, 0, 1.5f, 3, 0.5f);
  add(wall, 0, 0, 0, 0);
  TEST_ASSERT_EQUAL_INT(0, wb_collision_bounce_off_particles(drops, NULL, wall, NULL, (wb_bounce_t){1}));
}

// The squares around these two circles overlap, but the circles do not.
static void test_near_misses_do_not_bounce(void)
{
  add(drops, 1.6f, 1.6f, -1, -1);
  add(wall, 0, 0, 0, 0);
  TEST_ASSERT_EQUAL_INT(0, wb_collision_bounce_off_particles(drops, NULL, wall, NULL, (wb_bounce_t){1}));
}

static void test_placement_enlarges_the_particles(void)
{
  add(drops, 0, 0, 0, 0);
  add(wall, 0, 0, 0, 0);
  // Five times as large and turned, so the drop reaches 5 and the wall 1.
  wb_matrix_t placement = {.m11 = 3, .m12 = 4, .m21 = -4, .m22 = 3, .m41 = 5.9f};
  TEST_ASSERT_TRUE(wb_collision_between_particles(NULL, drops, &placement, wall, NULL));
  placement.m41 = 6.1f;
  TEST_ASSERT_FALSE(wb_collision_between_particles(NULL, drops, &placement, wall, NULL));
}

static void test_bounce_survives_a_skewed_placement(void)
{
  // Drawn moving by (-4, -7), so it should leave by (-4, 7).
  wb_particle_t* drop = add(drops, 0, 0, 1, -2);
  add(wall, 0, 0, 0, 0);
  const wb_matrix_t skewed = {.m11 = 2, .m12 = 1, .m21 = 3, .m22 = 4, .m42 = 1.5f};
  TEST_ASSERT_EQUAL_INT(1, wb_collision_bounce_off_particles(drops, &skewed, wall, NULL, (wb_bounce_t){1}));
  assert_point(
      -4, 7, wb_point(2 * drop->velocity.x + 3 * drop->velocity.y, drop->velocity.x + 4 * drop->velocity.y));

  const wb_matrix_t line = {.m11 = 2, .m12 = 1, .m21 = 4, .m22 = 2, .m42 = 1.5f};
  TEST_ASSERT_EQUAL_INT(0, wb_collision_bounce_off_particles(drops, &line, wall, NULL, (wb_bounce_t){1}));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_particles_touch_as_circles);
  RUN_TEST(test_collision_reports_where_and_which);
  RUN_TEST(test_empty_blasters_never_collide);
  RUN_TEST(test_placement_moves_turns_and_scales);
  RUN_TEST(test_bounce_reflects_and_ends_immortality);
  RUN_TEST(test_bounce_ignores_particles_leaving_or_apart);
  RUN_TEST(test_surface_of_many_particles_acts_as_one);
  RUN_TEST(test_particles_deep_inside_pass_through);
  RUN_TEST(test_small_particles_only_bounce_near_the_surface);
  RUN_TEST(test_only_up_splashes_off_a_side);
  RUN_TEST(test_moving_obstacle_pushes_particles);
  RUN_TEST(test_bounce_uses_the_drawn_direction);
  RUN_TEST(test_sprites_collide_by_shape_not_bounds);
  RUN_TEST(test_sprite_collides_with_itself_and_empty_sprite_with_nothing);
  RUN_TEST(test_particles_bounce_off_the_top_of_a_sprite);
  RUN_TEST(test_rising_obstacle_lifts_particles);
  RUN_TEST(test_particles_that_are_not_approaching_are_left_alone);
  RUN_TEST(test_near_misses_do_not_bounce);
  RUN_TEST(test_placement_enlarges_the_particles);
  RUN_TEST(test_bounce_survives_a_skewed_placement);
  return UNITY_END();
}
