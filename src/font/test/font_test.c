#include "unity.h"
#include <withbones/collision.h>
#include <withbones/font.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// Run from the repository root, like the tests that load the dinosaur.
static unsigned char ttf[1 << 17];
static unsigned char memory[1 << 21];
static wb_font_t *font;
static wb_mesh_t *mesh;
static const float red[4] = {1, 0, 0, 1};

void setUp(void)
{
    font = wb_font_bake(memory, sizeof(memory), ttf, 50, NULL);
    mesh = wb_mesh_alloc();
    TEST_ASSERT_NOT_NULL(font);
    TEST_ASSERT_NOT_NULL(mesh);
}

void tearDown(void)
{
    mesh = wb_mesh_free(mesh);
}

static float write_text(const char *text, float height, const wb_matrix_t *placement)
{
    wb_mesh_begin_compiling(mesh);
    float width = wb_font_add_text(font, mesh, text, height, wb_point(0, 0), red, placement);
    wb_mesh_end_compiling(mesh);
    return width;
}

static int letters_in(const char *text)
{
    write_text(text, 50, NULL);
    return wb_mesh_vertex_count(mesh) / 6;
}

static void assert_rect(wb_rect_t expected, wb_rect_t actual)
{
    TEST_ASSERT_FLOAT_WITHIN(0.01f, expected.origin.x, actual.origin.x);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, expected.origin.y, actual.origin.y);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, expected.size.width, actual.size.width);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, expected.size.height, actual.size.height);
}

static void test_image_is_white_letters_on_clear(void)
{
    wb_image_t image = wb_font_get_image(font);
    int solid = 0, clear = 0;
    for (int i = 0; i < image.width * image.height; i++) {
        const unsigned char *pixel = image.pixels + 4 * i;
        TEST_ASSERT_TRUE(pixel[0] == 255 && pixel[1] == 255 && pixel[2] == 255);
        solid += pixel[3] == 255;
        clear += pixel[3] == 0;
    }
    TEST_ASSERT_TRUE(solid > 1000);
    TEST_ASSERT_TRUE(clear > 1000);
}

static void test_letters_stand_on_the_baseline(void)
{
    write_text("H", 50, NULL);
    wb_rect_t tall = wb_mesh_bounds(mesh);
    TEST_ASSERT_FLOAT_WITHIN(1.01f, 0, tall.origin.y);
    TEST_ASSERT_TRUE(tall.size.height > 25 && tall.size.height < 50);
    write_text("g", 50, NULL);
    TEST_ASSERT_TRUE(wb_mesh_bounds(mesh).origin.y < -5);
}

// Draws an L, whose stem is on the left and whose foot is at the bottom.
static void test_letters_are_the_right_way_round(void)
{
    enum { SIDE = 32 };
    static float picture[SIDE * SIDE * 4];
    write_text("L", 50, NULL);
    wb_mesh_render_rect_to_data(mesh, wb_mesh_bounds(mesh), picture,
                                wb_size(SIDE, SIDE), wb_font_get_image(font));
    #define ALPHA(x, y) picture[4 * ((x) * SIDE + (y)) + 3]
    TEST_ASSERT_TRUE(ALPHA(6, 24) > 0.9f);
    TEST_ASSERT_TRUE(ALPHA(24, 5) > 0.9f);
    TEST_ASSERT_TRUE(ALPHA(24, 24) < 0.1f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0, picture[4 * (6 * SIDE + 24) + 1]);
    #undef ALPHA
}

static void test_width_adds_up_and_scales(void)
{
    float once = wb_font_text_width(font, "0", 50);
    TEST_ASSERT_TRUE(once > 10);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2 * once, wb_font_text_width(font, "0", 100));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, wb_font_text_width(font, "Hello 42", 30), write_text("Hello 42", 30, NULL));
    TEST_ASSERT_TRUE(wb_font_text_width(font, "a b", 50) > wb_font_text_width(font, "ab", 50));
    TEST_ASSERT_EQUAL_FLOAT(0, wb_font_text_width(font, "", 50));
}

static void test_kerning_pulls_pairs_together(void)
{
    float apart = wb_font_text_width(font, "A", 50) + wb_font_text_width(font, "V", 50);
    TEST_ASSERT_TRUE(wb_font_text_width(font, "AV", 50) < apart - 0.5f);
}

static void test_reads_utf8(void)
{
    font = wb_font_bake(memory, sizeof(memory), ttf, 50, "é€aé");
    TEST_ASSERT_NOT_NULL(font);
    TEST_ASSERT_EQUAL_INT(3, letters_in("€éa"));
    TEST_ASSERT_EQUAL_INT(0, letters_in("bc"));
    // A stray byte, a cut-off character, an overlong slash and a surrogate.
    TEST_ASSERT_EQUAL_INT(1, letters_in("\x80" "a"));
    TEST_ASSERT_EQUAL_INT(1, letters_in("a\xE2\x82"));
    TEST_ASSERT_EQUAL_INT(1, letters_in("\xC0\xAF" "a"));
    TEST_ASSERT_EQUAL_INT(1, letters_in("\xED\xA0\x80" "a"));
}

static void test_spaces_move_the_pen_but_draw_nothing(void)
{
    TEST_ASSERT_EQUAL_INT(0, letters_in("   "));
    TEST_ASSERT_EQUAL_INT(2, letters_in("a b"));
}

static void test_placement_moves_the_text(void)
{
    write_text("Hi", 50, NULL);
    wb_rect_t plain = wb_mesh_bounds(mesh);
    wb_matrix_t placement = wb_matrix_identity();
    placement.m11 = 2;
    placement.m41 = 100;
    placement.m42 = -30;
    write_text("Hi", 50, &placement);
    assert_rect(wb_rect(2 * plain.origin.x + 100, plain.origin.y - 30, 2 * plain.size.width, plain.size.height),
                wb_mesh_bounds(mesh));
}

static void test_text_can_ride_a_bone(void)
{
    wb_layer_t *arm = wb_layer_alloc();
    wb_layer_t *hand = wb_layer_new_child(arm);
    wb_animation_t *wave = wb_layer_new_animation(arm, "wave");
    wb_keyframe_t *key = wb_animation_new_keyframe(wave, WB_KEYFRAME_TYPE_TRANSLATION, 0);
    key->x = 10;
    key->y = 20;
    wb_layer_add_animation_selection(arm, "wave", 0);
    wb_layer_set_time(arm, 0);

    write_text("Hi", 50, NULL);
    wb_rect_t plain = wb_mesh_bounds(mesh);
    write_text("Hi", 50, wb_layer_get_matrix(hand));
    assert_rect(wb_rect(plain.origin.x + 10, plain.origin.y + 20, plain.size.width, plain.size.height),
                wb_mesh_bounds(mesh));
    wb_layer_free(arm);
}

static void test_text_explodes_in_its_own_colour(void)
{
    wb_blaster_t *debris = wb_blaster_alloc(4000);
    write_text("Boom", 50, NULL);
    int pieces = wb_blaster_add_mesh(debris, mesh, wb_font_get_image(font), wb_point(0, 0),
                                     (wb_burst_t){.resolution = 60});
    TEST_ASSERT_TRUE(pieces > 200);
    wb_blaster_launch(debris);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 1, wb_blaster_particles(debris)->colour[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0, wb_blaster_particles(debris)->colour[1]);
    wb_blaster_free(debris);
}

// Moves a drop down each column of a long line. A fine stamp stops it wherever
// there is ink, and the default one is too coarse to notice most of the strokes.
static int columns_that_bounce(const char *text, int resolution)
{
    wb_blaster_t *drop = wb_blaster_alloc(1);
    wb_blaster_add_cannon(drop, (wb_cannon_t){.size = 4});
    wb_blaster_launch(drop);
    wb_particle_t *particle = wb_blaster_particles(drop);
    float width = write_text(text, 50, NULL);
    int bounced = 0;
    for (float x = 1; x < width; x += 4) {
        for (float y = 45; y > 0; y -= 4) {
            particle->position = wb_point(x, y);
            particle->velocity = wb_point(0, -10);
            if (!wb_collision_bounce_off_mesh(drop, NULL, mesh, wb_font_get_image(font), NULL,
                                              (wb_bounce_t){.resolution = resolution})) continue;
            bounced++;
            break;
        }
    }
    wb_blaster_free(drop);
    return bounced * 100 / (int)ceilf((width - 1) / 4);
}

static void test_drops_bounce_off_text(void)
{
    TEST_ASSERT_TRUE(columns_that_bounce("0:12.34", 80) > 75);
    TEST_ASSERT_TRUE(columns_that_bounce("          ", 80) == 0);
}

static void test_too_little_memory_fails_at_any_size(void)
{
    static unsigned char guarded[1 << 20];
    size_t enough = 0;
    for (size_t size = 0; size < sizeof(guarded) - 16; size += 997) {
        memset(guarded, 0xA5, sizeof(guarded));
        wb_font_t *baked = wb_font_bake(guarded + 1, size, ttf, 50, "0123456789:.");
        for (int i = 0; i < 15; i++) TEST_ASSERT_EQUAL_HEX8(0xA5, guarded[1 + size + i]);
        if (!enough && baked) enough = size;
        TEST_ASSERT_TRUE(!enough || baked);
    }
    // What the header tells people to allow.
    TEST_ASSERT_TRUE(enough > 0 && enough <= 12 * 3 * 50 * 50 + 256 * 1024);
}

static void test_suggested_memory_is_enough_when_large(void)
{
    static unsigned char large[12 * 3 * 300 * 300 + 256 * 1024];
    TEST_ASSERT_NOT_NULL(wb_font_bake(large, sizeof(large), ttf, 300, "0123456789:."));
}

static void test_rejects_bad_input(void)
{
    TEST_ASSERT_NULL(wb_font_bake(memory, sizeof(memory), "wOF2 is not supported", 50, NULL));
    TEST_ASSERT_NULL(wb_font_bake(memory, sizeof(memory), ttf, 0, NULL));
    TEST_ASSERT_NULL(wb_font_bake(memory, sizeof(memory), ttf, NAN, NULL));
    TEST_ASSERT_NULL(wb_font_bake(memory, sizeof(memory), NULL, 50, NULL));
    TEST_ASSERT_NULL(wb_font_bake(NULL, 0, ttf, 50, NULL));
}

int main(void)
{
    FILE *file = fopen("viewer/shared/assets/TitanOne-Regular.ttf", "rb");
    if (!file || !fread(ttf, 1, sizeof(ttf), file)) {
        fprintf(stderr, "Cannot read the test font\n");
        return 1;
    }
    fclose(file);
    UNITY_BEGIN();
    RUN_TEST(test_image_is_white_letters_on_clear);
    RUN_TEST(test_letters_stand_on_the_baseline);
    RUN_TEST(test_letters_are_the_right_way_round);
    RUN_TEST(test_width_adds_up_and_scales);
    RUN_TEST(test_kerning_pulls_pairs_together);
    RUN_TEST(test_reads_utf8);
    RUN_TEST(test_spaces_move_the_pen_but_draw_nothing);
    RUN_TEST(test_placement_moves_the_text);
    RUN_TEST(test_text_can_ride_a_bone);
    RUN_TEST(test_text_explodes_in_its_own_colour);
    RUN_TEST(test_drops_bounce_off_text);
    RUN_TEST(test_too_little_memory_fails_at_any_size);
    RUN_TEST(test_suggested_memory_is_enough_when_large);
    RUN_TEST(test_rejects_bad_input);
    return UNITY_END();
}
