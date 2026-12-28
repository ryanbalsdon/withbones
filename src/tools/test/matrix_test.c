#include "unity.h"
#include <withbones/matrix.h>

// Moving, turning and stretching a point.

static wb_matrix_t matrix;

void setUp(void)
{
  matrix = wb_matrix_identity();
}

void tearDown(void)
{
}

static wb_vertex_t xy(float x, float y)
{
  return wb_vertex_xy(x, y);
}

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

// Stretched to (8, 14) around the centre, then turned to (-11, 5), then moved.
static void test_scales_then_rotates_around_the_centre_then_translates(void)
{
  wb_matrix_transform(&matrix, xy(10, 20), xy(1, 2), xy(2, 3), wb_vertex_z(90));
  assert_transform(xy(4, 6), xy(-1, 28));
}

static void test_parent_moves_everything_its_child_does(void)
{
  wb_matrix_transform(&matrix, xy(5, 7), xy(0, 0), xy(2, 3), wb_vertex_z(90));
  wb_matrix_transform(&matrix, xy(1, 2), xy(0, 0), xy(1, 1), wb_vertex_z(90));
  assert_transform(xy(3, 4), xy(-10, 1));
}

// A lopsided matrix, so that no two of its numbers can be mixed up.
static const wb_matrix_t skewed = {
    .m11 = 2, .m12 = 5, .m21 = 3, .m22 = 4, .m33 = 1, .m41 = 5, .m42 = 6, .m44 = 1};

static void test_movements_add_up_on_a_skewed_matrix(void)
{
  matrix = skewed;
  wb_matrix_transform(&matrix, xy(1, 2), xy(0, 0), xy(2, 3), wb_vertex_z(90));
  // (1, 1) goes to (-3, 2), then to (-2, 4), and then through the skewed matrix.
  assert_transform(xy(1, 1), xy(13, 12));

  matrix = skewed;
  wb_matrix_transform(&matrix, xy(1, 2), xy(0, 0), xy(2, 3), wb_vertex_z(180));
  // This time (1, 1) goes to (-2, -3) and then to (-1, -1).
  assert_transform(xy(1, 1), xy(0, -3));
}

static void test_opengl_gets_the_numbers_it_expects(void)
{
  // clang-format off
  const float expected[] = {3, 0, 0, 0,  0, 3, 0, 0,  0, 0, 1, 0,  0, 0, 0, 1};
  const float moved[] = {1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0,  7, 8, 0, 1};
  // clang-format on
  matrix = wb_matrix_scale(3);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, matrix.data, 16);
  matrix = wb_matrix_move(wb_point(7, 8));
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(moved, matrix.data, 16);
}

static void test_halfway_is_between_the_two_places(void)
{
  wb_matrix_t moved = wb_matrix_move(wb_point(7, 8));
  matrix = wb_matrix_halfway(&skewed, &moved);
  // The two put (1, 2) at (13, 19) and (8, 10).
  assert_transform(xy(1, 2), xy(10.5f, 14.5f));
}

static void test_directions_turn_and_stretch_but_do_not_move(void)
{
  wb_point_t there = wb_matrix_transform_direction(&skewed, wb_point(1, 2));
  TEST_ASSERT_EQUAL_FLOAT(8, there.x);
  TEST_ASSERT_EQUAL_FLOAT(13, there.y);
  wb_point_t back = wb_matrix_untransform_direction(&skewed, there);
  TEST_ASSERT_EQUAL_FLOAT(1, back.x);
  TEST_ASSERT_EQUAL_FLOAT(2, back.y);
}

static void test_flat_matrices_are_recognised(void)
{
  const wb_matrix_t line = {.m11 = 2, .m12 = 1, .m21 = 4, .m22 = 2}, point = {0};
  TEST_ASSERT_TRUE(wb_matrix_is_flat(&line));
  TEST_ASSERT_TRUE(wb_matrix_is_flat(&point));
  TEST_ASSERT_FALSE(wb_matrix_is_flat(&skewed));
}

static void test_scale_can_be_read_back_when_turned(void)
{
  const wb_matrix_t turned = {.m11 = 3, .m12 = 4, .m21 = -4, .m22 = 3};
  TEST_ASSERT_EQUAL_FLOAT(5, wb_matrix_get_scale(&turned));
}

static void test_half_turn_uses_both_parts_of_the_centre(void)
{
  wb_matrix_transform(&matrix, xy(0, 0), xy(1, 2), xy(2, 3), wb_vertex_z(180));
  assert_transform(xy(4, 6), xy(-5, -10));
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
  RUN_TEST(test_scales_then_rotates_around_the_centre_then_translates);
  RUN_TEST(test_parent_moves_everything_its_child_does);
  RUN_TEST(test_movements_add_up_on_a_skewed_matrix);
  RUN_TEST(test_opengl_gets_the_numbers_it_expects);
  RUN_TEST(test_halfway_is_between_the_two_places);
  RUN_TEST(test_directions_turn_and_stretch_but_do_not_move);
  RUN_TEST(test_flat_matrices_are_recognised);
  RUN_TEST(test_scale_can_be_read_back_when_turned);
  RUN_TEST(test_half_turn_uses_both_parts_of_the_centre);
  return UNITY_END();
}
