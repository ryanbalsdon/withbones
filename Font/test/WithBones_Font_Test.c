#include "unity.h"
#include "WithBones_Collision.h"
#include "WithBones_Font.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Run from the repository root, like the tests that load the dinosaur.
static unsigned char ttf[1 << 17];
static unsigned char memory[1 << 21];
static WithBones_Font *font;
static WithBones_Sprite_Mesh *mesh;
static const float red[4] = {1, 0, 0, 1};

void setUp(void)
{
    font = WithBones_Font_bake(memory, sizeof(memory), ttf, 50, NULL);
    mesh = WithBones_Sprite_Mesh_alloc();
    TEST_ASSERT_NOT_NULL(font);
    TEST_ASSERT_NOT_NULL(mesh);
}

void tearDown(void)
{
    mesh = WithBones_Sprite_Mesh_free(mesh);
}

static float write_text(const char *text, float height, const WithBones_2DGL_Matrix *placement)
{
    WithBones_Sprite_Mesh_beginCompiling(mesh);
    float width = WithBones_Font_addText(font, mesh, text, height, WithBones_Point_Make(0, 0), red, placement);
    WithBones_Sprite_Mesh_endCompiling(mesh);
    return width;
}

static int letters_in(const char *text)
{
    write_text(text, 50, NULL);
    return WithBones_Sprite_Mesh_vertexCount(mesh) / 6;
}

static void assert_rect(WithBones_Rect expected, WithBones_Rect actual)
{
    TEST_ASSERT_FLOAT_WITHIN(0.01f, expected.origin.x, actual.origin.x);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, expected.origin.y, actual.origin.y);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, expected.size.width, actual.size.width);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, expected.size.height, actual.size.height);
}

static void test_image_is_white_letters_on_clear(void)
{
    WithBones_Image image = WithBones_Font_getImage(font);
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
    WithBones_Rect tall = WithBones_Sprite_Mesh_bounds(mesh);
    TEST_ASSERT_FLOAT_WITHIN(1.01f, 0, tall.origin.y);
    TEST_ASSERT_TRUE(tall.size.height > 25 && tall.size.height < 50);
    write_text("g", 50, NULL);
    TEST_ASSERT_TRUE(WithBones_Sprite_Mesh_bounds(mesh).origin.y < -5);
}

// Draws an L, whose stem is on the left and whose foot is at the bottom.
static void test_letters_are_the_right_way_round(void)
{
    enum { SIDE = 32 };
    static float picture[SIDE * SIDE * 4];
    write_text("L", 50, NULL);
    WithBones_Sprite_Mesh_renderRectToData(mesh, WithBones_Sprite_Mesh_bounds(mesh), picture,
                                           WithBones_Size_Make(SIDE, SIDE), WithBones_Font_getImage(font));
    #define ALPHA(x, y) picture[4 * ((x) * SIDE + (y)) + 3]
    TEST_ASSERT_TRUE(ALPHA(6, 24) > 0.9f);
    TEST_ASSERT_TRUE(ALPHA(24, 5) > 0.9f);
    TEST_ASSERT_TRUE(ALPHA(24, 24) < 0.1f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0, picture[4 * (6 * SIDE + 24) + 1]);
    #undef ALPHA
}

static void test_width_adds_up_and_scales(void)
{
    float once = WithBones_Font_textWidth(font, "0", 50);
    TEST_ASSERT_TRUE(once > 10);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2 * once, WithBones_Font_textWidth(font, "0", 100));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, WithBones_Font_textWidth(font, "Hello 42", 30), write_text("Hello 42", 30, NULL));
    TEST_ASSERT_TRUE(WithBones_Font_textWidth(font, "a b", 50) > WithBones_Font_textWidth(font, "ab", 50));
    TEST_ASSERT_EQUAL_FLOAT(0, WithBones_Font_textWidth(font, "", 50));
}

static void test_kerning_pulls_pairs_together(void)
{
    float apart = WithBones_Font_textWidth(font, "A", 50) + WithBones_Font_textWidth(font, "V", 50);
    TEST_ASSERT_TRUE(WithBones_Font_textWidth(font, "AV", 50) < apart - 0.5f);
}

static void test_reads_utf8(void)
{
    font = WithBones_Font_bake(memory, sizeof(memory), ttf, 50, "é€aé");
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
    WithBones_Rect plain = WithBones_Sprite_Mesh_bounds(mesh);
    WithBones_2DGL_Matrix placement = WithBones_2DGL_Matrix_Identity();
    placement.m11 = 2;
    placement.m41 = 100;
    placement.m42 = -30;
    write_text("Hi", 50, &placement);
    assert_rect(WithBones_Rect_Make(2 * plain.origin.x + 100, plain.origin.y - 30, 2 * plain.size.width, plain.size.height),
                WithBones_Sprite_Mesh_bounds(mesh));
}

static void test_text_can_ride_a_bone(void)
{
    WithBones_Sprite_Layer *arm = WithBones_Sprite_Layer_alloc();
    WithBones_Sprite_Layer *hand = WithBones_Sprite_Layer_newChild(arm);
    WithBones_Sprite_Animation *wave = WithBones_Sprite_Layer_newAnimation(arm, "wave");
    WithBones_Sprite_Animation_Keyframe *key = WithBones_Sprite_Animation_newKeyframe(wave, WithBones_Animation_Keyframe_Type_Translation, 0);
    key->x = 10;
    key->y = 20;
    WithBones_Sprite_Layer_addAnimationSelection(arm, "wave", 0);
    WithBones_Sprite_Layer_setTime(arm, 0);

    write_text("Hi", 50, NULL);
    WithBones_Rect plain = WithBones_Sprite_Mesh_bounds(mesh);
    write_text("Hi", 50, WithBones_Sprite_Layer_getMatrix(hand));
    assert_rect(WithBones_Rect_Make(plain.origin.x + 10, plain.origin.y + 20, plain.size.width, plain.size.height),
                WithBones_Sprite_Mesh_bounds(mesh));
    WithBones_Sprite_Layer_free(arm);
}

static void test_text_explodes_in_its_own_colour(void)
{
    WithBones_ParticleBlaster *debris = WithBones_ParticleBlaster_alloc(4000);
    write_text("Boom", 50, NULL);
    int pieces = WithBones_ParticleBlaster_addMesh(debris, mesh, WithBones_Font_getImage(font), WithBones_Point_Make(0, 0),
                                                   (WithBones_ParticleBlaster_Burst){.resolution = 60});
    TEST_ASSERT_TRUE(pieces > 200);
    WithBones_ParticleBlaster_launch(debris);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 1, WithBones_ParticleBlaster_particles(debris)->colour[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0, WithBones_ParticleBlaster_particles(debris)->colour[1]);
    WithBones_ParticleBlaster_free(debris);
}

// Moves a drop down each column of a long line. A fine stamp stops it wherever
// there is ink, and the default one is too coarse to notice most of the strokes.
static int columns_that_bounce(const char *text, int resolution)
{
    WithBones_ParticleBlaster *drop = WithBones_ParticleBlaster_alloc(1);
    WithBones_ParticleBlaster_addCannon(drop, (WithBones_ParticleCannon){.size = 4});
    WithBones_ParticleBlaster_launch(drop);
    WithBones_Particle *particle = WithBones_ParticleBlaster_particles(drop);
    float width = write_text(text, 50, NULL);
    int bounced = 0;
    for (float x = 1; x < width; x += 4) {
        for (float y = 45; y > 0; y -= 4) {
            particle->position = WithBones_Point_Make(x, y);
            particle->velocity = WithBones_Point_Make(0, -10);
            if (!WithBones_Collision_bounceOffMesh(drop, NULL, mesh, WithBones_Font_getImage(font), NULL,
                                                   (WithBones_Collision_Bounce){.resolution = resolution})) continue;
            bounced++;
            break;
        }
    }
    WithBones_ParticleBlaster_free(drop);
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
        WithBones_Font *baked = WithBones_Font_bake(guarded + 1, size, ttf, 50, "0123456789:.");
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
    TEST_ASSERT_NOT_NULL(WithBones_Font_bake(large, sizeof(large), ttf, 300, "0123456789:."));
}

static void test_rejects_bad_input(void)
{
    TEST_ASSERT_NULL(WithBones_Font_bake(memory, sizeof(memory), "wOF2 is not supported", 50, NULL));
    TEST_ASSERT_NULL(WithBones_Font_bake(memory, sizeof(memory), ttf, 0, NULL));
    TEST_ASSERT_NULL(WithBones_Font_bake(memory, sizeof(memory), ttf, NAN, NULL));
    TEST_ASSERT_NULL(WithBones_Font_bake(memory, sizeof(memory), NULL, 50, NULL));
    TEST_ASSERT_NULL(WithBones_Font_bake(NULL, 0, ttf, 50, NULL));
}

int main(void)
{
    FILE *file = fopen("viewer/viewer-shared/assets/TitanOne-Regular.ttf", "rb");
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
