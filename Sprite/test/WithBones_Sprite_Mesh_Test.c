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

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_capacity_growth_preserves_positions_and_uvs);
    RUN_TEST(test_reset_empties_mesh_and_allows_reuse);
    RUN_TEST(test_triangle_interior_is_opaque);
    RUN_TEST(test_triangle_exterior_is_transparent);
    return UNITY_END();
}
