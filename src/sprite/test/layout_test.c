#include "unity.h"
#include <withbones/edit.h>
#include <string.h>

// A layout is where a sprite's layers go when nothing is playing.

static wb_sprite_t* sprite;

void setUp(void)
{
  sprite = wb_sprite_alloc();
  wb_sprite_add_layer(sprite, "body", NULL);
  wb_sprite_add_layer(sprite, "arm", "body");
  for (int layer = 0; layer < 2; layer++)
    for (int i = 0; i < 4; i++)
      wb_layer_set_vertex(wb_sprite_layer_at(sprite, layer), i, i % 2, i / 2);
}

void tearDown(void)
{
  sprite = wb_sprite_free(sprite);
}

static wb_layer_t* layer(const char* name)
{
  return wb_sprite_get_layer(sprite, name);
}

static void assert_corner(const char* name, int corner, float x, float y)
{
  wb_point_t corners[4];
  wb_sprite_render_to_mesh(sprite);
  wb_sprite_get_outline(sprite, wb_sprite_find_layer(sprite, name), corners);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, x, corners[corner].x);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, y, corners[corner].y);
}

static void add_wave(int type, float x, float y, float z)
{
  wb_sprite_add_animation(sprite, "wave", "arm");
  wb_sprite_add_keyframe(sprite, "wave", "arm", (wb_keyframe_t){.type = type, .x = x, .y = y, .z = z});
}

static void test_a_new_layer_stays_where_its_shape_is(void)
{
  assert_corner("arm", 0, 0, 0);
  assert_corner("arm", 3, 1, 1);
}

static void test_a_layout_shows_with_nothing_playing(void)
{
  // A quarter turn around its lower right corner, which is then put at (5, 2).
  wb_layer_set_layout(layer("arm"), (wb_layout_t){.pivot = {1, 0}, .position = {4, 2}, .rotation = 90});
  assert_corner("arm", 1, 5, 2);
  assert_corner("arm", 0, 5, 1);
  assert_corner("arm", 3, 4, 2);
}

static void test_children_move_with_their_parents_layout(void)
{
  wb_layer_set_layout(layer("body"), (wb_layout_t){.position = {10, 0}, .rotation = 90});
  wb_layer_set_layout(layer("arm"), (wb_layout_t){.position = {1, 0}});
  assert_corner("arm", 0, 10, 1);
}

static void test_animations_add_to_the_layout(void)
{
  wb_layer_set_layout(layer("arm"), (wb_layout_t){.pivot = {1, 0}, .position = {4, 2}, .rotation = 60});
  add_wave(WB_KEYFRAME_TYPE_TRANSLATION, 1, 0, 0);
  add_wave(WB_KEYFRAME_TYPE_ROTATION, 0, 0, 30);
  wb_sprite_reset_animation_selection(sprite, "wave");
  assert_corner("arm", 1, 6, 2);
  assert_corner("arm", 0, 6, 1);
  add_wave(WB_KEYFRAME_TYPE_PIVOT, -1, 0, 0);
  assert_corner("arm", 0, 5, 2); // it turns around this corner instead
}

static void test_playing_nothing_goes_back_to_the_layout(void)
{
  wb_layer_set_layout(layer("arm"), (wb_layout_t){.position = {4, 2}});
  add_wave(WB_KEYFRAME_TYPE_TRANSLATION, 1, 0, 0);
  wb_sprite_reset_animation_selection(sprite, "wave");
  assert_corner("arm", 0, 5, 2);
  wb_sprite_reset_animation_selection(sprite, NULL);
  assert_corner("arm", 0, 4, 2);
}

static void test_layouts_are_saved(void)
{
  static char text[8192];
  wb_layer_set_layout(layer("arm"), (wb_layout_t){.pivot = {1, 2}, .position = {3, 4}, .rotation = 5});
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, sizeof(text)) > 0);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  wb_layout_t layout = wb_layer_get_layout(layer("arm"));
  TEST_ASSERT_EQUAL_FLOAT(1, layout.pivot.x);
  TEST_ASSERT_EQUAL_FLOAT(2, layout.pivot.y);
  TEST_ASSERT_EQUAL_FLOAT(3, layout.position.x);
  TEST_ASSERT_EQUAL_FLOAT(4, layout.position.y);
  TEST_ASSERT_EQUAL_FLOAT(5, layout.rotation);
}

static void test_a_missing_layout_leaves_the_layer_alone(void)
{
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite,
                                      "{\"scale\": 1, \"layers\": [{\"name\": \"arm\", \"vertices\": "
                                      "[{\"x\": 7, \"y\": 8, \"u\": 0, \"v\": 0}, {\"u\": 0, \"v\": 0}, "
                                      "{\"u\": 0, \"v\": 0}, {\"u\": 0, \"v\": 0}]}]}"));
  assert_corner("arm", 0, 7, 8);
}

// ---- The place in the image is separate from the shape ----

// Half of an image that is twice as wide as it is high is a square.
static void cut_square_from_a_wide_image(void)
{
  for (int i = 0; i < 4; i++)
    wb_layer_set_uv(layer("arm"), i, i % 2 * 0.5f, i / 2);
}

static void test_wide_images_keep_their_shape(void)
{
  static char text[8192];
  cut_square_from_a_wide_image();
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, sizeof(text)) > 0);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  assert_corner("arm", 3, 1, 1);
  const wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  TEST_ASSERT_EQUAL_FLOAT(0.5f, wb_mesh_get_uvs(mesh)[6 + 1].u);
  TEST_ASSERT_EQUAL_FLOAT(1, wb_mesh_get_uvs(mesh)[6 + 1].v); // a mesh counts from the top
}

static void test_a_joint_takes_its_middle_from_the_shape(void)
{
  // One diagonal is longer, so the middle is not where the average is.
  wb_layer_set_vertex(layer("arm"), 3, 2, 2);
  const float us[4] = {0, 0.5f, 0, 1}, vs[4] = {0, 0, 0.5f, 1};
  for (int i = 0; i < 4; i++)
    wb_layer_set_uv(layer("arm"), i, us[i], vs[i]);
  wb_sprite_follow(sprite, "arm", 0, "body", false);
  const wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  // The third corner of the first triangle is the middle. The image is the shape at half size.
  wb_vertex_t middle = wb_mesh_get_positions(mesh)[6 + 2];
  wb_uv_t uv = wb_mesh_get_uvs(mesh)[6 + 2];
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, middle.x / 2, uv.u);
  // Now half as wide in the image. Only u changes, and the middle stays at the same part.
  for (int i = 0; i < 4; i++)
    wb_layer_set_uv(layer("arm"), i, us[i] / 2, vs[i]);
  uv = wb_mesh_get_uvs(wb_sprite_render_to_mesh(sprite))[6 + 2];
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, middle.x / 4, uv.u);
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 1 - middle.y / 2, uv.v);
}

static void test_setting_a_vertex_sets_both(void)
{
  wb_layer_set_uv(layer("arm"), 1, 0.25f, 0.5f);
  wb_corner_t corner = wb_layer_get_corner(layer("arm"), 1);
  TEST_ASSERT_EQUAL_FLOAT(1, corner.position.x);
  TEST_ASSERT_EQUAL_FLOAT(0.25f, corner.uv.u);
  wb_layer_set_vertex(layer("arm"), 1, 0.75f, 0);
  corner = wb_layer_get_corner(layer("arm"), 1);
  TEST_ASSERT_EQUAL_FLOAT(0.75f, corner.position.x);
  TEST_ASSERT_EQUAL_FLOAT(0.75f, corner.uv.u);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_a_new_layer_stays_where_its_shape_is);
  RUN_TEST(test_a_layout_shows_with_nothing_playing);
  RUN_TEST(test_children_move_with_their_parents_layout);
  RUN_TEST(test_animations_add_to_the_layout);
  RUN_TEST(test_playing_nothing_goes_back_to_the_layout);
  RUN_TEST(test_layouts_are_saved);
  RUN_TEST(test_a_missing_layout_leaves_the_layer_alone);
  RUN_TEST(test_wide_images_keep_their_shape);
  RUN_TEST(test_a_joint_takes_its_middle_from_the_shape);
  RUN_TEST(test_setting_a_vertex_sets_both);
  return UNITY_END();
}
