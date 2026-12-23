#include "unity.h"
#include "WithBones_2DGL.h"

static WithBones_2DGL_Matrix matrix;

void setUp(void)
{
    WithBones_2DGL_Matrix_initIdentity(&matrix);
}

void tearDown(void) {}

static WithBones_2DGL_Vertex xy(float x, float y)
{
    return WithBones_2DGL_Vertex_XYMake(x, y);
}

static void assert_transform(WithBones_2DGL_Vertex point, WithBones_2DGL_Vertex expected)
{
    WithBones_2DGL_Matrix_transformVertex(&matrix, &point);
    TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-6f, expected.data, point.data, 3);
}

static void test_vertex_stores_xyz_in_order(void)
{
    WithBones_2DGL_Vertex vertex = WithBones_2DGL_Vertex_Make(1, 2, 3);
    const float expected[] = {1, 2, 3};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, vertex.data, 3);
}

static void test_identity_preserves_basis_vectors(void)
{
    assert_transform(xy(1, 0), xy(1, 0));
    assert_transform(xy(0, 1), xy(0, 1));
}

static void test_neutral_transform_preserves_identity(void)
{
    WithBones_2DGL_Matrix identity = WithBones_2DGL_Matrix_Identity();
    WithBones_2DGL_Matrix_transform(&matrix, xy(0, 0), xy(0, 0), xy(1, 1), WithBones_2DGL_Vertex_ZMake(0));
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(identity.data, matrix.data, 16);
}

static void test_positive_rotation_is_counterclockwise(void)
{
    WithBones_2DGL_Matrix_transform(&matrix, xy(0, 0), xy(0, 0), xy(1, 1), WithBones_2DGL_Vertex_ZMake(90));
    assert_transform(xy(0, 1), xy(-1, 0));
}

static void test_scale_multiplies_coordinates(void)
{
    WithBones_2DGL_Matrix_transform(&matrix, xy(0, 0), xy(0, 0), xy(2, 2), WithBones_2DGL_Vertex_ZMake(0));
    assert_transform(xy(0.75f, 0.5f), xy(1.5f, 1));
}

static void test_translation_offsets_x(void)
{
    WithBones_2DGL_Matrix_transform(&matrix, xy(50, 0), xy(0, 0), xy(1, 1), WithBones_2DGL_Vertex_ZMake(0));
    assert_transform(xy(0.75f, 0.5f), xy(50.75f, 0.5f));
}

static void test_rotation_uses_supplied_pivot(void)
{
    WithBones_2DGL_Matrix_transform(&matrix, xy(0, 0), xy(0, 2), xy(1, 1), WithBones_2DGL_Vertex_ZMake(90));
    assert_transform(xy(0, 1), xy(1, 2));
}

static void test_parent_scale_applies_after_local_rotation(void)
{
    WithBones_2DGL_Matrix_transform(&matrix, xy(0, 0), xy(0, 0), xy(2, 2), WithBones_2DGL_Vertex_ZMake(0));
    WithBones_2DGL_Matrix_transform(&matrix, xy(0, 0), xy(0, 2), xy(1, 1), WithBones_2DGL_Vertex_ZMake(90));
    assert_transform(xy(0, 1), xy(2, 4));
}

static void test_blend_ratio_weights_first_transform(void)
{
    WithBones_2DGL_Matrix a = matrix, b = matrix;
    WithBones_2DGL_Matrix_transform(&a, xy(4, 8), xy(0, 0), xy(1, 1), WithBones_2DGL_Vertex_ZMake(0));
    WithBones_2DGL_Matrix_transform(&b, xy(0, 0), xy(0, 0), xy(9, 5), WithBones_2DGL_Vertex_ZMake(0));
    WithBones_2DGL_Matrix_blendMatrix(&a, &b, 0.25f, &matrix);
    assert_transform(xy(1, 1), xy(8, 6));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_vertex_stores_xyz_in_order);
    RUN_TEST(test_identity_preserves_basis_vectors);
    RUN_TEST(test_neutral_transform_preserves_identity);
    RUN_TEST(test_positive_rotation_is_counterclockwise);
    RUN_TEST(test_scale_multiplies_coordinates);
    RUN_TEST(test_translation_offsets_x);
    RUN_TEST(test_rotation_uses_supplied_pivot);
    RUN_TEST(test_parent_scale_applies_after_local_rotation);
    RUN_TEST(test_blend_ratio_weights_first_transform);
    return UNITY_END();
}
