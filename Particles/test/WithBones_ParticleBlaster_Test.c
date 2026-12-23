#include "unity.h"
#include "WithBones_ParticleBlaster.h"
#include <math.h>

static WithBones_ParticleBlaster *blaster;
static WithBones_ParticleBlaster_Settings *settings;

void setUp(void)
{
    blaster = WithBones_ParticleBlaster_alloc(64);
    TEST_ASSERT_NOT_NULL(blaster);
    settings = WithBones_ParticleBlaster_settings(blaster);
    settings->life = 100;
    settings->shrink = false;
    settings->burstScatter = 0;
    settings->floorRoughness = 0;
}

void tearDown(void)
{
    blaster = WithBones_ParticleBlaster_free(blaster);
    TEST_ASSERT_NULL(blaster);
}

static WithBones_Particle *particle(int index)
{
    TEST_ASSERT_LESS_THAN_INT(WithBones_ParticleBlaster_particleCount(blaster), index);
    return &WithBones_ParticleBlaster_particles(blaster)[index];
}

static WithBones_Particle *launch_one(float x, float y, float dx, float dy)
{
    WithBones_ParticleCannon cannon = {
        .position = {x, y}, .velocity = {dx, dy}, .colour = {1, 0.5f, 0.25f, 0.5f}, .size = 2
    };
    WithBones_ParticleBlaster_removeCannons(blaster);
    TEST_ASSERT_EQUAL_INT(1, WithBones_ParticleBlaster_addCannon(blaster, cannon));
    TEST_ASSERT_EQUAL_INT(1, WithBones_ParticleBlaster_launch(blaster));
    return particle(WithBones_ParticleBlaster_particleCount(blaster) - 1);
}

static void assert_point(float x, float y, WithBones_Point actual)
{
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, x, actual.x);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, y, actual.y);
}

static void test_invalid_capacity_is_rejected(void)
{
    TEST_ASSERT_NULL(WithBones_ParticleBlaster_alloc(0));
    TEST_ASSERT_NULL(WithBones_ParticleBlaster_alloc(-1));
    TEST_ASSERT_NULL(WithBones_ParticleBlaster_free(NULL));
}

static void test_launch_copies_the_cannon(void)
{
    settings->sizeScale = 1.5f;
    WithBones_Particle *shot = launch_one(1, 2, 3, 4);
    assert_point(1, 2, shot->position);
    assert_point(3, 4, shot->velocity);
    const float colour[] = {1, 0.5f, 0.25f, 0.5f};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(colour, shot->colour, 4);
    TEST_ASSERT_EQUAL_FLOAT(3, shot->size);
    TEST_ASSERT_TRUE(shot->life >= 90 && shot->life <= 100);
}

static void test_path_is_the_same_at_any_frame_rate(void)
{
    settings->gravity.y = -10;
    launch_one(0, 0, 3, 20);
    WithBones_ParticleBlaster_advanceTime(blaster, 2);
    assert_point(6, 20, particle(0)->position);
    assert_point(3, 0, particle(0)->velocity);

    WithBones_ParticleBlaster_removeCannons(blaster);
    launch_one(0, 0, 3, 20);
    for (int i = 0; i < 128; i++) WithBones_ParticleBlaster_advanceTime(blaster, 2 / 128.0f);
    assert_point(6, 20, particle(1)->position);
}

static void test_invalid_time_steps_are_ignored(void)
{
    launch_one(1, 1, 1, 1);
    WithBones_ParticleBlaster_advanceTime(blaster, 0);
    WithBones_ParticleBlaster_advanceTime(blaster, -1);
    WithBones_ParticleBlaster_advanceTime(blaster, NAN);
    WithBones_ParticleBlaster_advanceTime(blaster, INFINITY);
    assert_point(1, 1, particle(0)->position);
}

static void test_dead_particles_leave_the_others_in_order(void)
{
    for (int i = 0; i < 4; i++) launch_one(i, 0, 0, 0);
    particle(0)->life = particle(2)->life = 0.5f;
    WithBones_ParticleBlaster_advanceTime(blaster, 1);
    TEST_ASSERT_EQUAL_INT(2, WithBones_ParticleBlaster_particleCount(blaster));
    assert_point(1, 0, particle(0)->position);
    assert_point(3, 0, particle(1)->position);
}

static void test_launch_stops_at_capacity(void)
{
    for (int i = 0; i < 40; i++)
        WithBones_ParticleBlaster_addCannon(blaster, (WithBones_ParticleCannon){.size = 1});
    TEST_ASSERT_EQUAL_INT(40, WithBones_ParticleBlaster_launch(blaster));
    TEST_ASSERT_EQUAL_INT(24, WithBones_ParticleBlaster_launch(blaster));
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_launch(blaster));
    TEST_ASSERT_EQUAL_INT(64, WithBones_ParticleBlaster_particleCount(blaster));
}

static void test_automatic_launches_are_evenly_spaced(void)
{
    WithBones_ParticleBlaster_addCannon(blaster, (WithBones_ParticleCannon){.velocity = {8, 0}});
    settings->launchesPerSecond = 4;
    WithBones_ParticleBlaster_advanceTime(blaster, 0.125f);
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_particleCount(blaster));
    WithBones_ParticleBlaster_advanceTime(blaster, 0.75f);
    TEST_ASSERT_EQUAL_INT(3, WithBones_ParticleBlaster_particleCount(blaster));
    for (int i = 0; i < 3; i++) assert_point(5 - 2 * i, 0, particle(i)->position);
}

static void test_spray_stays_inside_its_box_and_cone(void)
{
    WithBones_ParticleCannon cannon = {
        .position = {10, 20}, .velocity = {0, 5}, .sprayAngle = 1, .spraySource = {4, 2}
    };
    WithBones_ParticleBlaster_addCannon(blaster, cannon);
    float widest = 0;
    for (int i = 0; i < 64; i++) {
        WithBones_ParticleBlaster_launch(blaster);
        WithBones_Particle *shot = particle(i);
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
    WithBones_ParticleCannon cannon = {.velocity = {1, 1}, .sprayAngle = 2, .spraySource = {9, 9}};
    WithBones_ParticleBlaster_addCannon(blaster, cannon);
    WithBones_ParticleBlaster_launch(blaster);
    WithBones_Particle first = *particle(0);

    WithBones_ParticleBlaster_reset(blaster);
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_particleCount(blaster));
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_cannonCount(blaster));
    TEST_ASSERT_TRUE(settings->shrink);
    WithBones_ParticleBlaster_addCannon(blaster, cannon);
    WithBones_ParticleBlaster_launch(blaster);
    assert_point(first.position.x, first.position.y, particle(0)->position);
    assert_point(first.velocity.x, first.velocity.y, particle(0)->velocity);
}

static void test_flat_floor_reverses_and_slows_a_fall(void)
{
    settings->floorPosition.y = 1;
    settings->floorNormal.y = 1;
    launch_one(0, 3, 1, -4);
    WithBones_ParticleBlaster_advanceTime(blaster, 1);
    assert_point(1, 2, particle(0)->position);
    assert_point(1, 2, particle(0)->velocity);
}

static void test_sloped_floor_reflects_along_its_normal(void)
{
    settings->floorNormal = WithBones_Point_Make(3, 3);
    settings->floorBounciness = 1;
    launch_one(0, 1, 0, -2);
    WithBones_ParticleBlaster_advanceTime(blaster, 1);
    assert_point(1, 0, particle(0)->position);
    assert_point(2, 0, particle(0)->velocity);
}

static void test_rough_floor_varies_each_bounce_within_limits(void)
{
    WithBones_ParticleBlaster_reset(blaster);
    TEST_ASSERT_TRUE(settings->floorRoughness > 0);
    settings->life = 100;
    settings->floorRoughness = 0.5f;
    settings->floorNormal.y = 1;
    for (int i = 0; i < 64; i++) launch_one(0, 1, 0, -10);
    WithBones_ParticleBlaster_advanceTime(blaster, 0.2f);
    float weakest = 10, strongest = 0, furthest_left = 0, furthest_right = 0;
    for (int i = 0; i < 64; i++) {
        WithBones_Point rebound = particle(i)->velocity;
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
    settings->floorNormal.x = -1;
    settings->floorBounciness = 1;
    launch_one(-1, 0, 2, 1);
    WithBones_ParticleBlaster_advanceTime(blaster, 1);
    assert_point(-1, 1, particle(0)->position);
    assert_point(-2, 1, particle(0)->velocity);
}

static void test_rain_ages_only_after_landing(void)
{
    settings->life = 1;
    settings->floorNormal.y = 1;
    WithBones_ParticleBlaster_addRain(blaster, WithBones_Point_Make(-5, 10), WithBones_Point_Make(5, 10), 2);
    WithBones_ParticleBlaster_launch(blaster);
    TEST_ASSERT_FLOAT_WITHIN(5, 0, particle(0)->position.x);
    for (int i = 0; i < 4; i++) WithBones_ParticleBlaster_advanceTime(blaster, 1);
    TEST_ASSERT_EQUAL_INT(1, WithBones_ParticleBlaster_particleCount(blaster));
    TEST_ASSERT_TRUE(particle(0)->immortal);
    for (int i = 0; i < 3; i++) WithBones_ParticleBlaster_advanceTime(blaster, 1);
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_particleCount(blaster));
}

static void test_rain_falls_steadily_until_it_lands(void)
{
    settings->gravity.y = -10;
    settings->floorNormal.y = 1;
    WithBones_ParticleBlaster_addRain(blaster, WithBones_Point_Make(0, 8), WithBones_Point_Make(0, 8), 6);
    WithBones_ParticleBlaster_launch(blaster);
    WithBones_ParticleBlaster_advanceTime(blaster, 1);
    assert_point(0, 2, particle(0)->position);
    assert_point(0, -6, particle(0)->velocity);
    WithBones_ParticleBlaster_advanceTime(blaster, 0.5f);
    assert_point(0, 3, particle(0)->velocity);
    WithBones_ParticleBlaster_advanceTime(blaster, 0.1f);
    assert_point(0, 2, particle(0)->velocity);
}

static void test_shrinking_is_even_or_eased(void)
{
    settings->shrink = true;
    launch_one(0, 0, 0, 0);
    particle(0)->launchLife = particle(0)->life = 2;
    WithBones_ParticleBlaster_advanceTime(blaster, 1);
    TEST_ASSERT_EQUAL_FLOAT(1, particle(0)->size);
    settings->easeOut = true;
    WithBones_ParticleBlaster_advanceTime(blaster, 0.0001f);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, sqrtf(2), particle(0)->size);
}

// Two pixels wide and one high: opaque red, then half-transparent green.
static const unsigned char pair[] = {255, 0, 0, 255,  0, 255, 0, 51};
static const WithBones_ParticleBlaster_Burst burst = {2, 10, {0.5f, 0.5f}};

static void test_image_becomes_one_coloured_cannon_per_cell(void)
{
    int added = WithBones_ParticleBlaster_addImage(blaster, (WithBones_Image){pair, 2, 1}, WithBones_Rect_Make(10, 20, 8, 4), burst);
    TEST_ASSERT_EQUAL_INT(2, added);
    WithBones_ParticleBlaster_launch(blaster);
    const float red[] = {1, 0, 0, 1}, green[] = {0, 1, 0, 0.2f};
    assert_point(12, 22, particle(0)->position);
    assert_point(-2.5f, 0, particle(0)->velocity);
    TEST_ASSERT_EQUAL_FLOAT(4, particle(0)->size);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(red, particle(0)->colour, 4);
    assert_point(16, 22, particle(1)->position);
    assert_point(2.5f, 0, particle(1)->velocity);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(green, particle(1)->colour, 4);
}

static void test_image_top_row_is_drawn_at_the_top(void)
{
    WithBones_ParticleBlaster_addImage(blaster, (WithBones_Image){pair, 1, 2}, WithBones_Rect_Make(0, 0, 1, 2), burst);
    WithBones_ParticleBlaster_launch(blaster);
    TEST_ASSERT_EQUAL_FLOAT(0.5f, particle(0)->position.y);
    TEST_ASSERT_EQUAL_FLOAT(1, particle(0)->colour[1]);
    TEST_ASSERT_EQUAL_FLOAT(1.5f, particle(1)->position.y);
    TEST_ASSERT_EQUAL_FLOAT(1, particle(1)->colour[0]);
}

static void test_burst_flies_away_from_its_centre(void)
{
    WithBones_ParticleBlaster_Burst from_below = {2, 10, {0.5f, 0}};
    WithBones_ParticleBlaster_addImage(blaster, (WithBones_Image){pair, 2, 1}, WithBones_Rect_Make(0, 0, 2, 1), from_below);
    WithBones_ParticleBlaster_launch(blaster);
    assert_point(-7.5f, 15, particle(0)->velocity);
    assert_point(7.5f, 15, particle(1)->velocity);
}

static void test_burst_scatter_is_on_by_default_and_limited(void)
{
    WithBones_ParticleBlaster_reset(blaster);
    TEST_ASSERT_TRUE(settings->burstScatter > 0);
    settings->burstScatter = 0.2f;
    const unsigned char red[] = {255, 0, 0, 255};
    WithBones_ParticleBlaster_addImage(blaster, (WithBones_Image){red, 1, 1}, WithBones_Rect_Make(0, 0, 1, 1),
                                       (WithBones_ParticleBlaster_Burst){1, 10, {0.5f, 0.5f}});
    float furthest = 0;
    bool left = false, right = false, up = false, down = false;
    for (int i = 0; i < 64; i++) {
        WithBones_ParticleBlaster_launch(blaster);
        WithBones_Point kick = particle(i)->velocity;
        furthest = fmaxf(furthest, hypotf(kick.x, kick.y));
        left |= kick.x < 0; right |= kick.x > 0; down |= kick.y < 0; up |= kick.y > 0;
    }
    TEST_ASSERT_TRUE(furthest > 1.5f && furthest <= 2.0001f);
    TEST_ASSERT_TRUE(left && right && up && down);
}

static void test_invisible_pixels_and_bad_stamps_add_nothing(void)
{
    const unsigned char clear[] = {255, 255, 255, 0};
    WithBones_Rect unit = WithBones_Rect_Make(0, 0, 1, 1);
    WithBones_ParticleBlaster_Burst none = {0, 1, {0, 0}}, huge = {100000, 1, {0, 0}};
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_addImage(blaster, (WithBones_Image){clear, 1, 1}, unit, burst));
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_addImage(blaster, (WithBones_Image){NULL, 1, 1}, unit, burst));
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_addImage(blaster, (WithBones_Image){pair, 2, 1}, unit, none));
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_addImage(blaster, (WithBones_Image){pair, 2, 1}, unit, huge));
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_addImage(blaster, (WithBones_Image){pair, 2, 1}, WithBones_Rect_Make(0, 0, 0, 1), burst));
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_addTexture(blaster, NULL, unit, burst));
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_cannonCount(blaster));
}

static void test_sprite_stamp_covers_the_drawn_pose(void)
{
    WithBones_Sprite *sprite = WithBones_Sprite_alloc();
    WithBones_ParticleBlaster_Burst fine = {4, 0, {0.5f, 0.5f}};
    TEST_ASSERT_EQUAL_INT(0, WithBones_ParticleBlaster_addSprite(blaster, sprite, WithBones_Point_Make(0, 0), fine));

    // Reaches from 1 to 2, outside the unit square.
    WithBones_Sprite_Layer *layer = WithBones_Sprite_addLayer(sprite, "body", NULL);
    for (int i = 0; i < 4; i++)
        WithBones_Sprite_Layer_setVertex(layer, i, 1 + i % 2, 1 + i / 2, WithBones_Sprite_Layer_FollowMode_Independent);
    WithBones_Sprite_setScale(sprite, 8);
    TEST_ASSERT_EQUAL_INT(16, WithBones_ParticleBlaster_addSprite(blaster, sprite, WithBones_Point_Make(100, 200), fine));
    WithBones_Sprite_free(sprite);

    WithBones_ParticleBlaster_launch(blaster);
    assert_point(109, 209, particle(0)->position);
    assert_point(115, 215, particle(15)->position);
    TEST_ASSERT_EQUAL_FLOAT(2, particle(0)->size);
    const float white[] = {1, 1, 1, 1};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(white, particle(0)->colour, 4);
}

static void test_mesh_has_a_centred_square_per_particle(void)
{
    launch_one(5, 6, 0, 0);
    launch_one(0, 0, 0, 0);
    WithBones_Sprite_Mesh *mesh = WithBones_ParticleBlaster_renderToMesh(blaster);
    TEST_ASSERT_EQUAL_INT(12, WithBones_Sprite_Mesh_vertexCount(mesh));
    const float square[] = {4, 5, 0,  6, 5, 0,  4, 7, 0,  4, 7, 0,  6, 5, 0,  6, 7, 0};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(square, WithBones_Sprite_Mesh_getVertexBuffer(mesh), 18);
}

static void test_fading_makes_particles_transparent(void)
{
    settings->fade = true;
    launch_one(0.5f, 0.5f, 0, 0);
    particle(0)->launchLife = particle(0)->life = 2;
    WithBones_ParticleBlaster_advanceTime(blaster, 1);
    float pixel[4];
    WithBones_Sprite_Mesh_renderToData(WithBones_ParticleBlaster_renderToMesh(blaster), pixel, WithBones_Size_Make(1, 1), NULL);
    const float expected[] = {0.25f, 0.125f, 0.0625f, 0.25f};
    TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-5f, expected, pixel, 4);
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
    return UNITY_END();
}
