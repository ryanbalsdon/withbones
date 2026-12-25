#include "unity.h"
#include <withbones/matrix.h>

static wb_matrix_t matrix;

void setUp(void) { matrix = wb_matrix_identity(); }

void tearDown(void) {}

static wb_vertex_t xy(float x, float y) { return wb_vertex_xy(x, y); }

static void assert_transform(wb_vertex_t point, wb_vertex_t expected)
{
  wb_matrix_transform_vertex(&matrix, &point);
  TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-6f, expected.data, point.data, 3);
}

static void test_identity_preserves_basis_vectors(void)
{
  assert_transform(xy(1, 0), xy(1, 0));
  assert_transform(xy(0, 1), xy(0, 1));
}

static void test_neutral_transform_preserves_identity(void)
{
  wb_matrix_t identity = wb_matrix_identity();
  wb_matrix_transform(&matrix, xy(0, 0), xy(0, 0), xy(1, 1), wb_vertex_z(0));
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(identity.data, matrix.data, 16);
}

static void test_positive_rotation_is_counterclockwise(void)
{
  wb_matrix_transform(&matrix, xy(0, 0), xy(0, 0), xy(1, 1), wb_vertex_z(90));
  assert_transform(xy(0, 1), xy(-1, 0));
}

static void test_scale_multiplies_coordinates(void)
{
  wb_matrix_transform(&matrix, xy(0, 0), xy(0, 0), xy(2, 2), wb_vertex_z(0));
  assert_transform(xy(0.75f, 0.5f), xy(1.5f, 1));
}

static void test_translation_offsets_x(void)
{
  wb_matrix_transform(&matrix, xy(50, 0), xy(0, 0), xy(1, 1), wb_vertex_z(0));
  assert_transform(xy(0.75f, 0.5f), xy(50.75f, 0.5f));
}

static void test_rotation_uses_supplied_pivot(void)
{
  wb_matrix_transform(&matrix, xy(0, 0), xy(0, 2), xy(1, 1), wb_vertex_z(90));
  assert_transform(xy(0, 1), xy(1, 2));
}

static void test_parent_scale_applies_after_local_rotation(void)
{
  wb_matrix_transform(&matrix, xy(0, 0), xy(0, 0), xy(2, 2), wb_vertex_z(0));
  wb_matrix_transform(&matrix, xy(0, 0), xy(0, 2), xy(1, 1), wb_vertex_z(90));
  assert_transform(xy(0, 1), xy(2, 4));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_identity_preserves_basis_vectors);
  RUN_TEST(test_neutral_transform_preserves_identity);
  RUN_TEST(test_positive_rotation_is_counterclockwise);
  RUN_TEST(test_scale_multiplies_coordinates);
  RUN_TEST(test_translation_offsets_x);
  RUN_TEST(test_rotation_uses_supplied_pivot);
  RUN_TEST(test_parent_scale_applies_after_local_rotation);
  return UNITY_END();
}
