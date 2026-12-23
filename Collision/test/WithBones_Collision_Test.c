#include "unity.h"
#include "WithBones_Collision.h"
#include <math.h>

static WithBones_ParticleBlaster *drops, *wall;
static WithBones_Sprite *left, *right;

void setUp(void)
{
    drops = WithBones_ParticleBlaster_alloc(8);
    wall = WithBones_ParticleBlaster_alloc(8);
    left = WithBones_Sprite_alloc();
    right = WithBones_Sprite_alloc();
    TEST_ASSERT_NOT_NULL(drops);
    TEST_ASSERT_NOT_NULL(wall);
    TEST_ASSERT_NOT_NULL(left);
    TEST_ASSERT_NOT_NULL(right);
}

void tearDown(void)
{
    drops = WithBones_ParticleBlaster_free(drops);
    wall = WithBones_ParticleBlaster_free(wall);
    left = WithBones_Sprite_free(left);
    right = WithBones_Sprite_free(right);
}

static WithBones_Particle *add(WithBones_ParticleBlaster *blaster, float x, float y, float dx, float dy)
{
    int index = WithBones_ParticleBlaster_particleCount(blaster);
    WithBones_ParticleBlaster_removeCannons(blaster);
    WithBones_ParticleBlaster_addCannon(blaster, (WithBones_ParticleCannon){
        .position = {x, y}, .velocity = {dx, dy}, .size = 2, .immortal = true
    });
    TEST_ASSERT_EQUAL_INT(1, WithBones_ParticleBlaster_launch(blaster));
    return &WithBones_ParticleBlaster_particles(blaster)[index];
}

static WithBones_2DGL_Matrix place(float x, float y, float scale, float degrees)
{
    WithBones_2DGL_Matrix matrix = WithBones_2DGL_Matrix_Identity();
    WithBones_2DGL_Matrix_transform(&matrix, WithBones_2DGL_Vertex_XYMake(x, y), WithBones_2DGL_Vertex_XYMake(0, 0),
                                    WithBones_2DGL_Vertex_XYMake(scale, scale), WithBones_2DGL_Vertex_ZMake(degrees));
    return matrix;
}

static void add_triangle(WithBones_Sprite *sprite, float x0, float y0, float x1, float y1, float x2, float y2)
{
    WithBones_Sprite_Layer *layer = WithBones_Sprite_addLayer(sprite, "body", NULL);
    TEST_ASSERT_NOT_NULL(layer);
    const float corners[4][2] = {{x0, y0}, {x1, y1}, {x2, y2}, {x2, y2}};
    for (int i = 0; i < 4; i++)
        WithBones_Sprite_Layer_setVertex(layer, i, corners[i][0], corners[i][1],
                                         WithBones_Sprite_Layer_FollowMode_Independent);
}

static void assert_point(float x, float y, WithBones_Point actual)
{
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, x, actual.x);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, y, actual.y);
}

static void test_particles_touch_as_circles(void)
{
    add(drops, 0, 0, 0, 0);
    // The corners of the squares overlap here but the circles do not.
    add(wall, 1.5f, 1.5f, 0, 0);
    TEST_ASSERT_FALSE(WithBones_Collision_betweenParticles(NULL, drops, NULL, wall, NULL));
    add(wall, 1.2f, 1.6f, 0, 0);
    TEST_ASSERT_TRUE(WithBones_Collision_betweenParticles(NULL, drops, NULL, wall, NULL));
}

static void test_collision_reports_where_and_which(void)
{
    WithBones_Collision collision = {.point = {-1, -1}};
    add(drops, 50, 0, 0, 0);
    add(wall, 0, 0, 0, 0);
    TEST_ASSERT_FALSE(WithBones_Collision_betweenParticles(&collision, drops, NULL, wall, NULL));
    assert_point(-1, -1, collision.point);
    add(drops, 1, 1, 7, 0);
    TEST_ASSERT_TRUE(WithBones_Collision_betweenParticles(&collision, drops, NULL, wall, NULL));
    assert_point(0.5f, 0.5f, collision.point);
    TEST_ASSERT_EQUAL_FLOAT(7, collision.a.velocity.x);
    assert_point(0, 0, collision.b.position);
}

static void test_empty_blasters_never_collide(void)
{
    TEST_ASSERT_FALSE(WithBones_Collision_betweenParticles(NULL, drops, NULL, wall, NULL));
    add(drops, 0, 0, 0, 0);
    TEST_ASSERT_FALSE(WithBones_Collision_betweenParticles(NULL, drops, NULL, wall, NULL));
    TEST_ASSERT_FALSE(WithBones_Collision_betweenParticles(NULL, wall, NULL, drops, NULL));
}

static void test_placement_moves_turns_and_scales(void)
{
    add(drops, 4, 0, 0, 0);
    add(wall, 0, 0, 0, 0);
    WithBones_2DGL_Matrix quarter_turn = place(0, -4, 1, 90), triple = place(0, 0, 3, 90);
    WithBones_Collision collision;
    TEST_ASSERT_TRUE(WithBones_Collision_betweenParticles(&collision, drops, &quarter_turn, wall, NULL));
    assert_point(0, 0, collision.point);
    TEST_ASSERT_TRUE(WithBones_Collision_betweenParticles(NULL, drops, NULL, wall, &triple));
}

static void test_bounce_reflects_and_ends_immortality(void)
{
    WithBones_Particle *drop = add(drops, 0, 1.5f, 3, -4);
    add(wall, 0, 0, 0, 0);
    WithBones_Collision_Bounce half = {.bounciness = 0.5f};
    TEST_ASSERT_EQUAL_INT(1, WithBones_Collision_bounceOffParticles(drops, NULL, wall, NULL, half));
    assert_point(3, 2, drop->velocity);
    TEST_ASSERT_TRUE(drop->immortal);

    drop->velocity.y = -4;
    half.endImmortality = true;
    WithBones_Collision_bounceOffParticles(drops, NULL, wall, NULL, half);
    TEST_ASSERT_FALSE(drop->immortal);
}

static void test_bounce_ignores_particles_leaving_or_apart(void)
{
    WithBones_Particle *leaving = add(drops, 0, 1.5f, 0, 4);
    WithBones_Particle *apart = add(drops, 0, 9, 0, -4);
    add(wall, 0, 0, 0, 0);
    TEST_ASSERT_EQUAL_INT(0, WithBones_Collision_bounceOffParticles(drops, NULL, wall, NULL, (WithBones_Collision_Bounce){1}));
    assert_point(0, 4, leaving->velocity);
    assert_point(0, -4, apart->velocity);
}

static void test_surface_of_many_particles_acts_as_one(void)
{
    WithBones_Particle *drop = add(drops, 0, 1, 2, -4);
    for (int x = -2; x <= 2; x++) add(wall, x, 0, 0, 0);
    TEST_ASSERT_EQUAL_INT(1, WithBones_Collision_bounceOffParticles(drops, NULL, wall, NULL, (WithBones_Collision_Bounce){1}));
    assert_point(2, 4, drop->velocity);
}

static void test_particles_deep_inside_pass_through(void)
{
    WithBones_Particle *drop = add(drops, 0, 0, 0, -4);
    for (int i = 0; i < 4; i++) add(wall, i % 2 - 0.5f, i / 2 - 0.5f, 0, 0);
    TEST_ASSERT_EQUAL_INT(0, WithBones_Collision_bounceOffParticles(drops, NULL, wall, NULL, (WithBones_Collision_Bounce){1}));
    assert_point(0, -4, drop->velocity);
}

static void test_small_particles_only_bounce_near_the_surface(void)
{
    // A solid 40 by 40 block, stamped into cells 2 wide.
    const unsigned char solid[] = {255, 255, 255, 255};
    WithBones_ParticleBlaster *block = WithBones_ParticleBlaster_alloc(400);
    WithBones_ParticleBlaster_addImage(block, (WithBones_Image){solid, 1, 1}, WithBones_Rect_Make(0, 0, 40, 40),
                                       (WithBones_ParticleBlaster_Burst){.resolution = 20});
    TEST_ASSERT_EQUAL_INT(400, WithBones_ParticleBlaster_launch(block));
    WithBones_Particle *drop = add(drops, 0, 0, 0, 0);
    drop->size = 1;
    for (float x = 10; x < 30; x += 0.37f) {
        for (float y = 8; y < 45; y += 0.25f) {
            drop->position = WithBones_Point_Make(x, y);
            drop->velocity = WithBones_Point_Make(0, -4);
            int bounced = WithBones_Collision_bounceOffParticles(drops, NULL, block, NULL, (WithBones_Collision_Bounce){1});
            if (y > 38.5f && y < 40) {
                TEST_ASSERT_EQUAL_INT(1, bounced);
                TEST_ASSERT_FLOAT_WITHIN(0.5f, 4, drop->velocity.y);
            }
            if (y < 34 || y > 41) TEST_ASSERT_EQUAL_INT(0, bounced);
        }
    }
    WithBones_ParticleBlaster_free(block);
}

static void test_only_up_splashes_off_a_side(void)
{
    WithBones_Particle *drop = add(drops, 1.2f, 1.2f, 1, -4);
    add(wall, 0, 0, 0, 0);
    WithBones_Collision_Bounce splash = {.bounciness = 0.25f, .onlyUp = true};
    TEST_ASSERT_EQUAL_INT(1, WithBones_Collision_bounceOffParticles(drops, NULL, wall, NULL, splash));
    assert_point(1, 1, drop->velocity);
}

static void test_moving_obstacle_pushes_particles(void)
{
    WithBones_Particle *drop = add(drops, 1.5f, 0, 0, 0);
    add(wall, 0, 0, 0, 0);
    WithBones_Collision_Bounce shove = {.bounciness = 1, .obstacleVelocity = {5, 0}};
    TEST_ASSERT_EQUAL_INT(1, WithBones_Collision_bounceOffParticles(drops, NULL, wall, NULL, shove));
    assert_point(10, 0, drop->velocity);
}

static void test_bounce_uses_the_drawn_direction(void)
{
    // Turned a quarter and doubled, moving along +x is drawn as moving up.
    WithBones_Particle *drop = add(drops, 0, 0, 3, 1);
    WithBones_2DGL_Matrix turned = place(0, 0, 2, 90);
    add(wall, 0, 2, 0, 0);
    TEST_ASSERT_EQUAL_INT(1, WithBones_Collision_bounceOffParticles(drops, &turned, wall, NULL, (WithBones_Collision_Bounce){1}));
    assert_point(-3, 1, drop->velocity);

    WithBones_2DGL_Matrix flat = place(0, 0, 0, 0);
    TEST_ASSERT_EQUAL_INT(0, WithBones_Collision_bounceOffParticles(drops, &flat, wall, NULL, (WithBones_Collision_Bounce){1}));
}

static void test_sprites_collide_by_shape_not_bounds(void)
{
    // Two triangles facing each other across a diagonal gap in the same square.
    add_triangle(left, 0, 0, 0.7f, 0, 0, 0.7f);
    add_triangle(right, 1, 1, 0.3f, 1, 1, 0.3f);
    TEST_ASSERT_FALSE(WithBones_Collision_betweenSprites(NULL, left, NULL, right, NULL));

    WithBones_2DGL_Matrix closer = place(0.35f, 0.35f, 1, 0);
    WithBones_Collision collision;
    TEST_ASSERT_TRUE(WithBones_Collision_betweenSprites(&collision, left, &closer, right, NULL));
    TEST_ASSERT_FLOAT_WITHIN(0.15f, 1.35f, collision.point.x + collision.point.y);

    WithBones_2DGL_Matrix away = place(5, 0, 1, 0);
    TEST_ASSERT_FALSE(WithBones_Collision_betweenSprites(NULL, left, &away, right, NULL));
}

static void test_sprite_collides_with_itself_and_empty_sprite_with_nothing(void)
{
    add_triangle(left, 0, 0, 1, 0, 0, 1);
    TEST_ASSERT_TRUE(WithBones_Collision_betweenSprites(NULL, left, NULL, left, NULL));
    TEST_ASSERT_FALSE(WithBones_Collision_betweenSprites(NULL, left, NULL, right, NULL));
}

static void test_particles_bounce_off_the_top_of_a_sprite(void)
{
    for (int i = 0; i < 4; i++) {
        WithBones_Sprite_Layer *layer = i ? WithBones_Sprite_getLayer(left, "box") : WithBones_Sprite_addLayer(left, "box", NULL);
        WithBones_Sprite_Layer_setVertex(layer, i, i % 2, i / 2, WithBones_Sprite_Layer_FollowMode_Independent);
    }
    WithBones_Sprite_setScale(left, 40);
    WithBones_Particle *drop = add(drops, 20, 40.5f, 2, -6);
    WithBones_Particle *miss = add(drops, 20, 60, 0, -6);
    TEST_ASSERT_EQUAL_INT(1, WithBones_Collision_bounceOffSprite(drops, NULL, left, NULL, (WithBones_Collision_Bounce){0.5f}));
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 2, drop->velocity.x);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 3, drop->velocity.y);
    assert_point(0, -6, miss->velocity);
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
    return UNITY_END();
}
