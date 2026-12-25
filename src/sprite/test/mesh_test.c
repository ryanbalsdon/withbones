#include "unity.h"
#include <withbones/mesh.h>

static wb_mesh_t* mesh;
// clang-format off
static float xyz[] = {0, 0, 0,  0.5f, 0, 0,  0, 0.5f, 0};
static float uv[] = {0, 0,  1, 0.2f,  0, 1};
static float rgba[] = {1, 0, 0, 1,  0, 1, 0, 1,  0, 0, 1, 1};
// clang-format on

void setUp(void)
{
  mesh = wb_mesh_alloc();
  TEST_ASSERT_NOT_NULL(mesh);
  wb_mesh_clear(mesh);
  wb_mesh_add_vertices(mesh, xyz, uv, rgba, 3);
}

void tearDown(void)
{
  mesh = wb_mesh_free(mesh);
  TEST_ASSERT_NULL(mesh);
}

static void test_capacity_growth_preserves_positions_and_uvs(void)
{
  wb_mesh_increase_capacity_to(mesh, 12);
  wb_mesh_increase_capacity_to(mesh, 1);
  TEST_ASSERT_EQUAL_INT(3, wb_mesh_vertex_count(mesh));
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(xyz, wb_mesh_get_vertex_buffer(mesh), 9);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(uv, wb_mesh_get_tex_coord_buffer(mesh), 6);
}

static void test_clear_empties_mesh_and_allows_reuse(void)
{
  wb_mesh_clear(mesh);
  TEST_ASSERT_EQUAL_INT(0, wb_mesh_vertex_count(mesh));

  // clang-format off
  float replacement[] = {1, 1, 0,  0, 1, 0,  1, 0, 0};
  // clang-format on
  wb_mesh_add_vertices(mesh, replacement, uv, rgba, 3);
  TEST_ASSERT_EQUAL_INT(3, wb_mesh_vertex_count(mesh));
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(replacement, wb_mesh_get_vertex_buffer(mesh), 9);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(uv, wb_mesh_get_tex_coord_buffer(mesh), 6);
}

// The diagonal runs from (8, 0) to (0, 8). Check only pixels whose
// entire area lies strictly inside or outside the triangle.
static void test_triangle_interior_is_opaque(void)
{
  float pixels[16 * 16 * 4] = {0};
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), pixels, wb_size(16, 16), (wb_image_t){0});
  for (int x = 1; x < 6; x++)
    for (int y = 1; x + y + 2 < 8; y++) TEST_ASSERT_EQUAL_FLOAT(1, pixels[(x * 16 + y) * 4 + 3]);
}

static void test_triangle_exterior_is_transparent(void)
{
  float pixels[16 * 16 * 4];
  for (int i = 0; i < 16 * 16; i++) pixels[i * 4 + 3] = 1;
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), pixels, wb_size(16, 16), (wb_image_t){0});
  for (int x = 0; x < 16; x++)
    for (int y = 0; y < 16; y++)
      if (x + y > 8) TEST_ASSERT_EQUAL_FLOAT(0, pixels[(x * 16 + y) * 4 + 3]);
}

static const float red[] = {1, 0, 0, 1}, half_blue[] = {0, 0, 1, 0.5f};

static void test_overlapping_colours_blend_in_order(void)
{
  float pixel[4];
  wb_rect_t unit = wb_rect(0, 0, 1, 1);
  wb_mesh_clear(mesh);
  wb_mesh_add_rect(mesh, unit, red);
  wb_mesh_add_rect(mesh, unit, half_blue);
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), pixel, wb_size(1, 1), (wb_image_t){0});
  const float purple[] = {0.5f, 0, 0.5f, 1};
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(purple, pixel, 4);
}

// The diagonal between the two triangles runs through the middle of pixels.
static void test_shared_edges_are_drawn_once(void)
{
  float pixels[8 * 8 * 4];
  wb_mesh_clear(mesh);
  wb_mesh_add_rect(mesh, wb_rect(0, 0, 1, 1), half_blue);
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), pixels, wb_size(8, 8), (wb_image_t){0});
  for (int i = 0; i < 8 * 8; i++) TEST_ASSERT_EQUAL_FLOAT(0.5f, pixels[i * 4 + 3]);
}

static void test_colours_blend_between_corners(void)
{
  float middle[4];
  wb_rect_t around_centroid = wb_rect(0.5f / 3 - 0.01f, 0.5f / 3 - 0.01f, 0.02f, 0.02f);
  wb_mesh_render_rect_to_data(mesh, around_centroid, middle, wb_size(1, 1), (wb_image_t){0});
  const float grey[] = {1 / 3.0f, 1 / 3.0f, 1 / 3.0f, 1};
  TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-3f, grey, middle, 4);
}

static void test_bounds_surround_every_vertex(void)
{
  wb_mesh_add_rect(mesh, wb_rect(-2, 0.25f, 1, 3), red);
  wb_rect_t bounds = wb_mesh_bounds(mesh);
  TEST_ASSERT_EQUAL_FLOAT(-2, bounds.origin.x);
  TEST_ASSERT_EQUAL_FLOAT(0, bounds.origin.y);
  TEST_ASSERT_EQUAL_FLOAT(2.5f, bounds.size.width);
  TEST_ASSERT_EQUAL_FLOAT(3.25f, bounds.size.height);
  wb_mesh_clear(mesh);
  TEST_ASSERT_EQUAL_FLOAT(0, wb_mesh_bounds(mesh).size.width);
}

static void test_vertices_without_colours_are_white(void)
{
  wb_mesh_clear(mesh);
  TEST_ASSERT_TRUE(wb_mesh_add_vertices(mesh, xyz, uv, NULL, 3));
  TEST_ASSERT_EACH_EQUAL_FLOAT(1, wb_mesh_get_colour_buffer(mesh), 3 * 4);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_capacity_growth_preserves_positions_and_uvs);
  RUN_TEST(test_clear_empties_mesh_and_allows_reuse);
  RUN_TEST(test_triangle_interior_is_opaque);
  RUN_TEST(test_triangle_exterior_is_transparent);
  RUN_TEST(test_overlapping_colours_blend_in_order);
  RUN_TEST(test_shared_edges_are_drawn_once);
  RUN_TEST(test_colours_blend_between_corners);
  RUN_TEST(test_bounds_surround_every_vertex);
  RUN_TEST(test_vertices_without_colours_are_white);
  return UNITY_END();
}
