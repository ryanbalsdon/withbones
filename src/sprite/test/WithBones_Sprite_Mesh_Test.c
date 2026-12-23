#include "unity.h"
#include "WithBones_Sprite_Mesh.h"

static WithBones_Sprite_Mesh *mesh;
static float xyz[] = {0, 0, 0,  0.5f, 0, 0,  0, 0.5f, 0};
static float uv[] = {0, 0,  1, 0.2f,  0, 1};
static float rgba[] = {1, 0, 0, 1,  0, 1, 0, 1,  0, 0, 1, 1};

void setUp(void)
{
    mesh = WithBones_Sprite_Mesh_alloc();
    TEST_ASSERT_NOT_NULL(mesh);
    WithBones_Sprite_Mesh_beginCompiling(mesh);
    WithBones_Sprite_Mesh_addVertices(mesh, xyz, uv, rgba, 3);
    WithBones_Sprite_Mesh_endCompiling(mesh);
}

void tearDown(void)
{
    mesh = WithBones_Sprite_Mesh_free(mesh);
    TEST_ASSERT_NULL(mesh);
}

static void test_capacity_growth_preserves_positions_and_uvs(void)
{
    WithBones_Sprite_Mesh_increaseCapacityTo(mesh, 12);
    WithBones_Sprite_Mesh_increaseCapacityTo(mesh, 1);
    TEST_ASSERT_EQUAL_INT(3, WithBones_Sprite_Mesh_vertexCount(mesh));
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(xyz, WithBones_Sprite_Mesh_getVertexBuffer(mesh), 9);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(uv, WithBones_Sprite_Mesh_getTexCoordBuffer(mesh), 6);
}

static void test_reset_empties_mesh_and_allows_reuse(void)
{
    WithBones_Sprite_Mesh_reset(mesh);
    TEST_ASSERT_EQUAL_INT(0, WithBones_Sprite_Mesh_vertexCount(mesh));

    float replacement[] = {1, 1, 0,  0, 1, 0,  1, 0, 0};
    WithBones_Sprite_Mesh_beginCompiling(mesh);
    WithBones_Sprite_Mesh_addVertices(mesh, replacement, uv, rgba, 3);
    WithBones_Sprite_Mesh_endCompiling(mesh);
    TEST_ASSERT_EQUAL_INT(3, WithBones_Sprite_Mesh_vertexCount(mesh));
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(replacement, WithBones_Sprite_Mesh_getVertexBuffer(mesh), 9);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(uv, WithBones_Sprite_Mesh_getTexCoordBuffer(mesh), 6);
}

// The diagonal runs from (8, 0) to (0, 8). Check only pixels whose
// entire area lies strictly inside or outside the triangle.
static void test_triangle_interior_is_opaque(void)
{
    float pixels[16 * 16 * 4] = {0};
    WithBones_Sprite_Mesh_renderToData(mesh, pixels, WithBones_Size_Make(16, 16), NULL);
    for (int x = 1; x < 6; x++)
        for (int y = 1; x + y + 2 < 8; y++)
            TEST_ASSERT_EQUAL_FLOAT(1, pixels[(x * 16 + y) * 4 + 3]);
}

static void test_triangle_exterior_is_transparent(void)
{
    float pixels[16 * 16 * 4];
    for (int i = 0; i < 16 * 16; i++) pixels[i * 4 + 3] = 1;
    WithBones_Sprite_Mesh_renderToData(mesh, pixels, WithBones_Size_Make(16, 16), NULL);
    for (int x = 0; x < 16; x++)
        for (int y = 0; y < 16; y++)
            if (x + y > 8)
                TEST_ASSERT_EQUAL_FLOAT(0, pixels[(x * 16 + y) * 4 + 3]);
}

static const float red[] = {1, 0, 0, 1}, half_blue[] = {0, 0, 1, 0.5f};

static void test_overlapping_colours_blend_in_order(void)
{
    float pixel[4];
    WithBones_Rect unit = WithBones_Rect_Make(0, 0, 1, 1);
    WithBones_Sprite_Mesh_beginCompiling(mesh);
    WithBones_Sprite_Mesh_addRect(mesh, unit, red);
    WithBones_Sprite_Mesh_addRect(mesh, unit, half_blue);
    WithBones_Sprite_Mesh_renderToData(mesh, pixel, WithBones_Size_Make(1, 1), NULL);
    const float purple[] = {0.5f, 0, 0.5f, 1};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(purple, pixel, 4);
}

// The diagonal between the two triangles runs through the middle of pixels.
static void test_shared_edges_are_drawn_once(void)
{
    float pixels[8 * 8 * 4];
    WithBones_Sprite_Mesh_beginCompiling(mesh);
    WithBones_Sprite_Mesh_addRect(mesh, WithBones_Rect_Make(0, 0, 1, 1), half_blue);
    WithBones_Sprite_Mesh_renderToData(mesh, pixels, WithBones_Size_Make(8, 8), NULL);
    for (int i = 0; i < 8 * 8; i++) TEST_ASSERT_EQUAL_FLOAT(0.5f, pixels[i * 4 + 3]);
}

static void test_colours_blend_between_corners(void)
{
    float middle[4];
    WithBones_Rect around_centroid = WithBones_Rect_Make(0.5f / 3 - 0.01f, 0.5f / 3 - 0.01f, 0.02f, 0.02f);
    WithBones_Sprite_Mesh_renderRectToData(mesh, around_centroid, middle, WithBones_Size_Make(1, 1), (WithBones_Image){0});
    const float grey[] = {1 / 3.0f, 1 / 3.0f, 1 / 3.0f, 1};
    TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-3f, grey, middle, 4);
}

static void test_bounds_surround_every_vertex(void)
{
    WithBones_Sprite_Mesh_addRect(mesh, WithBones_Rect_Make(-2, 0.25f, 1, 3), red);
    WithBones_Rect bounds = WithBones_Sprite_Mesh_bounds(mesh);
    TEST_ASSERT_EQUAL_FLOAT(-2, bounds.origin.x);
    TEST_ASSERT_EQUAL_FLOAT(0, bounds.origin.y);
    TEST_ASSERT_EQUAL_FLOAT(2.5f, bounds.size.width);
    TEST_ASSERT_EQUAL_FLOAT(3.25f, bounds.size.height);
    WithBones_Sprite_Mesh_beginCompiling(mesh);
    TEST_ASSERT_EQUAL_FLOAT(0, WithBones_Sprite_Mesh_bounds(mesh).size.width);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_capacity_growth_preserves_positions_and_uvs);
    RUN_TEST(test_reset_empties_mesh_and_allows_reuse);
    RUN_TEST(test_triangle_interior_is_opaque);
    RUN_TEST(test_triangle_exterior_is_transparent);
    RUN_TEST(test_overlapping_colours_blend_in_order);
    RUN_TEST(test_shared_edges_are_drawn_once);
    RUN_TEST(test_colours_blend_between_corners);
    RUN_TEST(test_bounds_surround_every_vertex);
    return UNITY_END();
}
