#include "unity.h"
#include <withbones/mesh.h>

// Building a mesh, and drawing it without OpenGL.

static wb_mesh_t* mesh;
// clang-format off
static const wb_vertex_t corners[] = {{.x = 0, .y = 0}, {.x = 0.5f, .y = 0}, {.x = 0, .y = 0.5f}};
static const wb_uv_t uvs[] = {{0, 0}, {1, 0.2f}, {0, 1}};
static const wb_colour_t colours[] = {{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}};
// clang-format on

void setUp(void)
{
  mesh = wb_mesh_alloc();
  TEST_ASSERT_NOT_NULL(mesh);
  wb_mesh_remove_vertices(mesh);
  wb_mesh_add_vertices(mesh, corners, uvs, colours, 3);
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
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(corners, wb_mesh_get_positions(mesh), 9);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(uvs, wb_mesh_get_uvs(mesh), 6);
}

static void test_clear_empties_mesh_and_allows_reuse(void)
{
  wb_mesh_remove_vertices(mesh);
  TEST_ASSERT_EQUAL_INT(0, wb_mesh_vertex_count(mesh));

  // clang-format off
  const wb_vertex_t replacement[] = {{.x = 1, .y = 1}, {.x = 0, .y = 1}, {.x = 1, .y = 0}};
  // clang-format on
  wb_mesh_add_vertices(mesh, replacement, uvs, colours, 3);
  TEST_ASSERT_EQUAL_INT(3, wb_mesh_vertex_count(mesh));
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(replacement, wb_mesh_get_positions(mesh), 9);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(uvs, wb_mesh_get_uvs(mesh), 6);
}

// The diagonal runs from (8, 0) to (0, 8). Check only pixels whose
// entire area lies strictly inside or outside the triangle.
static void test_triangle_interior_is_opaque(void)
{
  float pixels[16 * 16 * 4] = {0};
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), pixels, wb_size(16, 16), (wb_image_t){0});
  for (int x = 1; x < 6; x++)
    for (int y = 1; x + y + 2 < 8; y++)
      TEST_ASSERT_EQUAL_FLOAT(1, pixels[(x * 16 + y) * 4 + 3]);
}

static void test_triangle_exterior_is_transparent(void)
{
  float pixels[16 * 16 * 4];
  for (int i = 0; i < 16 * 16; i++)
    pixels[i * 4 + 3] = 1;
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), pixels, wb_size(16, 16), (wb_image_t){0});
  for (int x = 0; x < 16; x++)
    for (int y = 0; y < 16; y++)
      if (x + y > 8) TEST_ASSERT_EQUAL_FLOAT(0, pixels[(x * 16 + y) * 4 + 3]);
}

static const wb_colour_t red = {1, 0, 0, 1}, half_blue = {0, 0, 1, 0.5f};

static void test_overlapping_colours_blend_in_order(void)
{
  float pixel[4];
  wb_rect_t unit = wb_rect(0, 0, 1, 1);
  wb_mesh_remove_vertices(mesh);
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
  wb_mesh_remove_vertices(mesh);
  wb_mesh_add_rect(mesh, wb_rect(0, 0, 1, 1), half_blue);
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), pixels, wb_size(8, 8), (wb_image_t){0});
  for (int i = 0; i < 8 * 8; i++)
    TEST_ASSERT_EQUAL_FLOAT(0.5f, pixels[i * 4 + 3]);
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
  wb_mesh_remove_vertices(mesh);
  TEST_ASSERT_EQUAL_FLOAT(0, wb_mesh_bounds(mesh).size.width);
}

static void test_vertices_without_colours_are_white(void)
{
  wb_mesh_remove_vertices(mesh);
  TEST_ASSERT_TRUE(wb_mesh_add_vertices(mesh, corners, uvs, NULL, 3));
  TEST_ASSERT_EACH_EQUAL_FLOAT(1, wb_mesh_get_colours(mesh), 3 * 4);
}

static void test_adding_nothing_succeeds(void)
{
  TEST_ASSERT_TRUE(wb_mesh_add_vertices(mesh, NULL, NULL, NULL, 0));
  TEST_ASSERT_TRUE(wb_mesh_add_vertices(mesh, NULL, NULL, NULL, -3));
  TEST_ASSERT_EQUAL_INT(3, wb_mesh_vertex_count(mesh));
  TEST_ASSERT_TRUE(wb_mesh_increase_capacity_to(mesh, 0));
}

static void test_colours_are_stored_already_multiplied_by_alpha(void)
{
  const wb_colour_t faded = {0.8f, 0.4f, 0.2f, 0.5f}, too_solid = {0.8f, 0.4f, 0.2f, 1.5f};
  wb_mesh_remove_vertices(mesh);
  wb_mesh_add_rect(mesh, wb_rect(0, 0, 1, 1), faded);
  wb_mesh_add_rect(mesh, wb_rect(0, 0, 1, 1), too_solid);
  const float multiplied[] = {0.4f, 0.2f, 0.1f, 0.5f};
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(multiplied, wb_mesh_get_colours(mesh), 4);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(&too_solid, wb_mesh_get_colours(mesh) + 6, 3);
}

static void test_empty_mesh_has_empty_bounds(void)
{
  wb_mesh_remove_vertices(mesh);
  wb_rect_t bounds = wb_mesh_bounds(mesh);
  const float nothing[4] = {0};
  TEST_ASSERT_EQUAL_MEMORY(nothing, &bounds, sizeof(bounds));
}

// Four different pixels: red and half-transparent green above blue and white.
// clang-format off
static const unsigned char four[] = {255, 0, 0, 255,  0, 255, 0, 51,
                                     0, 0, 255, 255,  255, 255, 255, 255};
// clang-format on
static const wb_image_t picture = {four, 2, 2};
static const wb_colour_t white = {1, 1, 1, 1};

static void test_images_are_drawn_the_right_way_up(void)
{
  float pixels[2 * 2 * 4];
  wb_mesh_remove_vertices(mesh);
  wb_mesh_add_rect(mesh, wb_rect(0, 0, 1, 1), white);
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), pixels, wb_size(2, 2), picture);
  // Pixels go up each column, starting from the left one.
  // clang-format off
  const float expected[] = {0, 0, 1, 1,  1, 0, 0, 1,
                            1, 1, 1, 1,  0, 0.2f, 0, 0.2f};
  // clang-format on
  TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-6f, expected, pixels, 16);
}

static void test_images_are_tinted_by_the_colour(void)
{
  float pixel[4];
  const wb_colour_t tint = {0.5f, 0.5f, 1, 0.5f};
  wb_mesh_remove_vertices(mesh);
  wb_mesh_add_rect(mesh, wb_rect(0, 0, 1, 1), tint);
  wb_mesh_render_rect_to_data(mesh, wb_rect(0.5f, 0.5f, 0.5f, 0.5f), pixel, wb_size(1, 1), picture);
  const float faint_green[] = {0, 0.05f, 0, 0.1f};
  TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-6f, faint_green, pixel, 4);
}

static void test_uvs_outside_the_image_use_its_edge(void)
{
  float pixel[4];
  const wb_uv_t before[] = {{-3, -3}, {-3, -3}, {-3, -3}}, after[] = {{5, 5}, {5, 5}, {5, 5}};
  const wb_rect_t inside = wb_rect(0.1f, 0.1f, 0.1f, 0.1f);
  wb_mesh_remove_vertices(mesh);
  wb_mesh_add_vertices(mesh, corners, before, NULL, 3);
  wb_mesh_render_rect_to_data(mesh, inside, pixel, wb_size(1, 1), picture);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(&red, pixel, 4);
  wb_mesh_add_vertices(mesh, corners, after, NULL, 3);
  wb_mesh_render_rect_to_data(mesh, inside, pixel, wb_size(1, 1), picture);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(&white, pixel, 4);
}

static void test_triangles_look_the_same_from_any_corner(void)
{
  enum { SIDE = 16 };
  static float first[SIDE * SIDE * 4], other[SIDE * SIDE * 4];
  const int orders[6][3] = {{0, 1, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}, {1, 0, 2}, {0, 2, 1}};
  const wb_vertex_t lopsided[] = {{.x = 0.9f, .y = 0.3f}, {.x = 0.45f, .y = 0.95f}, {.x = 0.05f, .y = 0.1f}};
  for (int i = 0; i < 6; i++)
  {
    wb_vertex_t positions[3];
    for (int j = 0; j < 3; j++)
      positions[j] = lopsided[orders[i][j]];
    wb_mesh_remove_vertices(mesh);
    wb_mesh_add_vertices(mesh, positions, uvs, NULL, 3);
    wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), i == 0 ? first : other, wb_size(SIDE, SIDE),
                                (wb_image_t){0});
    if (i > 0) TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-5f, first, other, SIDE * SIDE * 4);
  }
  TEST_ASSERT_EQUAL_FLOAT(1, first[4 * (7 * SIDE + 7) + 3]);
}

static void test_incomplete_triangles_and_empty_views_draw_nothing(void)
{
  float pixel[4] = {9, 9, 9, 9};
  const wb_rect_t empty[] = {wb_rect(0.1f, 0.1f, 0, 1), wb_rect(0.1f, 0.1f, 1, 0)};
  for (int i = 0; i < 2; i++)
  {
    wb_mesh_render_rect_to_data(mesh, empty[i], pixel, wb_size(1, 1), (wb_image_t){0});
    TEST_ASSERT_EACH_EQUAL_FLOAT(0, pixel, 4);
  }
  wb_mesh_remove_vertices(mesh);
  wb_mesh_add_vertices(mesh, corners, uvs, NULL, 2);
  wb_mesh_render_rect_to_data(mesh, wb_rect(0.1f, 0.1f, 0.1f, 0.1f), pixel, wb_size(1, 1), (wb_image_t){0});
  TEST_ASSERT_EACH_EQUAL_FLOAT(0, pixel, 4);
}

static void test_rect_shows_the_whole_image(void)
{
  wb_mesh_remove_vertices(mesh);
  wb_mesh_add_rect(mesh, wb_rect(2, 3, 4, 5), white);
  const wb_vertex_t* positions = wb_mesh_get_positions(mesh);
  const wb_uv_t* shown = wb_mesh_get_uvs(mesh);
  for (int i = 0; i < 6; i++)
  {
    // Images start at the top left.
    TEST_ASSERT_EQUAL_FLOAT((positions[i].x - 2) / 4, shown[i].u);
    TEST_ASSERT_EQUAL_FLOAT(1 - (positions[i].y - 3) / 5, shown[i].v);
  }
}

// Four squares meet in the middle of a pixel, so its centre is on all of their edges.
static void test_neighbours_never_share_a_pixel(void)
{
  float pixels[3 * 3 * 4];
  wb_mesh_remove_vertices(mesh);
  for (int i = 0; i < 4; i++)
    wb_mesh_add_rect(mesh, wb_rect(1.5f * (i % 2), 1.5f * (i / 2), 1.5f, 1.5f), half_blue);
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 3, 3), pixels, wb_size(3, 3), (wb_image_t){0});
  for (int i = 0; i < 3 * 3; i++)
    TEST_ASSERT_EQUAL_FLOAT(0.5f, pixels[4 * i + 3]);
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
  RUN_TEST(test_adding_nothing_succeeds);
  RUN_TEST(test_colours_are_stored_already_multiplied_by_alpha);
  RUN_TEST(test_empty_mesh_has_empty_bounds);
  RUN_TEST(test_images_are_drawn_the_right_way_up);
  RUN_TEST(test_images_are_tinted_by_the_colour);
  RUN_TEST(test_uvs_outside_the_image_use_its_edge);
  RUN_TEST(test_triangles_look_the_same_from_any_corner);
  RUN_TEST(test_incomplete_triangles_and_empty_views_draw_nothing);
  RUN_TEST(test_rect_shows_the_whole_image);
  RUN_TEST(test_neighbours_never_share_a_pixel);
  return UNITY_END();
}
