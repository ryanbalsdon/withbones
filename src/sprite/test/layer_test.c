#include "unity.h"
#include <withbones/sprite.h>
#include "layer.h"
#include <stdio.h>

// How layers move the layers below them. Each one is a square, so its corners are easy to predict.

static wb_sprite_t* sprite;

static wb_layer_t* add_layer(const char* name, const char* parent, float low)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, name, parent);
  TEST_ASSERT_NOT_NULL(layer);
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(layer, i, i % 2 ? 1 : low, i / 2 ? 1 : low);
  return layer;
}

void setUp(void)
{
  sprite = wb_sprite_alloc();
  TEST_ASSERT_NOT_NULL(sprite);
  add_layer("parent", NULL, 0);
}

void tearDown(void)
{
  sprite = wb_sprite_free(sprite);
}

static void test_layers_are_found_at_any_depth(void)
{
  add_layer("bob", "parent", 0.5f);
  add_layer("billy", "parent", 0.5f);
  add_layer("bob second", "bob", 0.5f);
  TEST_ASSERT_EQUAL_STRING("bob", wb_layer_get_name(wb_sprite_get_layer(sprite, "bob")));
  TEST_ASSERT_EQUAL_STRING("billy", wb_layer_get_name(wb_sprite_get_layer(sprite, "billy")));
  TEST_ASSERT_EQUAL_STRING("bob second", wb_layer_get_name(wb_sprite_get_layer(sprite, "bob second")));
  TEST_ASSERT_NULL(wb_sprite_get_layer(sprite, "joe"));
}

static void assert_quad(const float* xyz, float low, float high)
{
  // clang-format off
  const float expected[] = {
    low, low, 0,  high, low, 0,   high, high, 0,
    low, low, 0,  high, high, 0,  low, high, 0,
  };
  // clang-format on
  TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-6f, expected, xyz, 18);
}

static void test_unit_quad_covers_every_pixel(void)
{
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  TEST_ASSERT_EQUAL_INT(6, wb_mesh_vertex_count(mesh));
  assert_quad(wb_mesh_get_positions(mesh)->data, 0, 1);

  float pixels[2 * 2 * 4];
  wb_mesh_render_rect_to_data(mesh, wb_rect(0, 0, 1, 1), pixels, wb_size(2, 2), (wb_image_t){0});
  TEST_ASSERT_EACH_EQUAL_FLOAT(1, pixels, 16);
}

static void add_scale(const char* layer, const char* name, float factor)
{
  wb_sprite_add_animation(sprite, name, layer);
  wb_sprite_add_keyframe(sprite, name, layer,
                         (wb_keyframe_t){.type = WB_KEYFRAME_TYPE_SCALE, .x = factor, .y = factor});
}

static void add_animated_child(void)
{
  add_layer("child", "parent", 0.5f);
  add_scale("parent", "grow", 2);
  add_scale("parent", "shrink child", 2);
  add_scale("child", "shrink child", 0.1f);
}

static void assert_pose(float parent_high, float child_low, float child_high)
{
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  TEST_ASSERT_EQUAL_INT(12, wb_mesh_vertex_count(mesh));
  const float* vertices = wb_mesh_get_positions(mesh)->data;
  assert_quad(vertices, 0, parent_high);
  assert_quad(vertices + 18, child_low, child_high);
}

static void test_child_inherits_parent_scale(void)
{
  add_animated_child();
  assert_pose(1, 0.5f, 1);
  wb_sprite_reset_animation_selection(sprite, "grow");
  assert_pose(2, 1, 2);
}

static void test_layers_are_drawn_in_the_order_they_are_added(void)
{
  add_layer("second", NULL, 0.25f);
  add_layer("third", "parent", 0.5f);
  const float* vertices = wb_mesh_get_positions(wb_sprite_render_to_mesh(sprite))->data;
  assert_quad(vertices, 0, 1);
  assert_quad(vertices + 18, 0.25f, 1);
  assert_quad(vertices + 36, 0.5f, 1);
}

// Finds which layer was drawn at each turn, by where its lower left corner is.
static void assert_drawn(float first, float second, float third)
{
  const wb_vertex_t* corners = wb_mesh_get_positions(wb_sprite_render_to_mesh(sprite));
  TEST_ASSERT_EQUAL_FLOAT(first, corners[0].x);
  TEST_ASSERT_EQUAL_FLOAT(second, corners[6].x);
  TEST_ASSERT_EQUAL_FLOAT(third, corners[12].x);
}

static void test_the_render_order_can_change_between_draws(void)
{
  add_layer("second", NULL, 0.25f);
  add_layer("third", "parent", 0.5f);
  assert_drawn(0, 0.25f, 0.5f);
  wb_layer_set_render_order(wb_sprite_get_layer(sprite, "parent"), 1);
  assert_drawn(0.25f, 0.5f, 0);
  wb_layer_set_render_order(wb_sprite_get_layer(sprite, "third"), -1);
  assert_drawn(0.5f, 0.25f, 0);
  // Layers with the same number go back to the order they were added in.
  wb_layer_set_render_order(wb_sprite_get_layer(sprite, "parent"), 0);
  wb_layer_set_render_order(wb_sprite_get_layer(sprite, "third"), 0);
  assert_drawn(0, 0.25f, 0.5f);
  add_layer("fourth", NULL, 0.75f);
  wb_layer_set_render_order(wb_sprite_get_layer(sprite, "fourth"), -1);
  assert_drawn(0.75f, 0, 0.25f);
}

static void test_replacing_selection_clears_child_scale(void)
{
  add_animated_child();
  wb_sprite_reset_animation_selection(sprite, "shrink child");
  assert_pose(2, 0.1f, 0.2f);
  wb_sprite_reset_animation_selection(sprite, "grow");
  assert_pose(2, 1, 2);
}

static void test_selections_combine_on_every_layer(void)
{
  add_animated_child();
  wb_sprite_reset_animation_selection(sprite, "grow");
  wb_sprite_add_animation_selection(sprite, "shrink child", 0);
  assert_pose(4, 0.2f, 0.4f);
}

static void test_a_corner_can_follow_the_parent(void)
{
  add_layer("child", "parent", 0.5f);
  add_layer("tip", "child", 0.5f);
  add_scale("child", "grow", 2);
  add_scale("tip", "grow", 3);
  wb_sprite_follow(sprite, "tip", 0, "child", false);
  wb_sprite_reset_animation_selection(sprite, "grow");
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);

  TEST_ASSERT_EQUAL_INT(24, wb_mesh_vertex_count(mesh));
  const float expected[] = {1, 1, 0, 6, 3, 0};
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, wb_mesh_get_positions(mesh) + 12, 6);
}

static void test_matrix_places_things_on_the_bone(void)
{
  add_animated_child();
  wb_sprite_set_scale(sprite, 10);
  wb_sprite_reset_animation_selection(sprite, "shrink child");
  wb_sprite_render_to_mesh(sprite);
  wb_vertex_t point = wb_vertex_xy(1, 0.5f);
  wb_matrix_transform_vertex(wb_layer_get_matrix(wb_sprite_get_layer(sprite, "child")), &point);
  TEST_ASSERT_EQUAL_FLOAT(2, point.x);
  TEST_ASSERT_EQUAL_FLOAT(1, point.y);
}

static void test_reload_preserves_hierarchy_tracks_and_geometry(void)
{
  add_animated_child();
  static char text[8192];
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, sizeof(text)) > 0);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  assert_pose(1, 0.5f, 1);
  wb_sprite_reset_animation_selection(sprite, "grow");
  wb_sprite_add_animation_selection(sprite, "shrink child", 0);
  assert_pose(4, 0.2f, 0.4f);
}

static wb_sprite_t* load_layer(const char* details)
{
  char text[1024];
  snprintf(text, sizeof(text), "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"only\", %s}]}",
           details);
  return wb_sprite_load(sprite, text);
}

static void test_hidden_layers_stay_hidden_after_a_reload(void)
{
  TEST_ASSERT_NOT_NULL(load_layer("\"hidden\": true, \"cut\": [0, 0, 1, 1]"));
  TEST_ASSERT_EQUAL_INT(0, wb_mesh_vertex_count(wb_sprite_render_to_mesh(sprite)));
  char text[1024];
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, sizeof(text)) > 0);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  TEST_ASSERT_EQUAL_INT(0, wb_mesh_vertex_count(wb_sprite_render_to_mesh(sprite)));
}

static void test_a_layer_without_a_picture_only_moves_its_children(void)
{
  const char* text =
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"bone\", \"translation\": [5, 0], "
      "\"children\": [{\"name\": \"child\", \"cut\": [0, 0, 1, 1], \"shape\": [1, -1, 2, 0]}]}]}";
  char saved[1024];
  for (int i = 0; i < 2; i++)
  {
    TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, i == 0 ? text : saved));
    TEST_ASSERT_FALSE(wb_layer_has_picture(wb_sprite_get_layer(sprite, "bone")));
    TEST_ASSERT_TRUE(wb_layer_has_picture(wb_sprite_get_layer(sprite, "child")));
    // The bounds are only around the child. The bone's own place, at (5, 0), is not in them.
    wb_rect_t bounds = wb_mesh_bounds(wb_sprite_render_to_mesh(sprite));
    TEST_ASSERT_EQUAL_FLOAT(6, bounds.origin.x);
    TEST_ASSERT_EQUAL_FLOAT(1, bounds.origin.y);
    TEST_ASSERT_EQUAL_FLOAT(1, bounds.size.width);
    TEST_ASSERT_EQUAL_FLOAT(1, bounds.size.height);
    TEST_ASSERT_TRUE(wb_sprite_save(sprite, saved, sizeof(saved)) > 0);
  }
}

static void test_setting_a_corner_gives_a_layer_a_picture(void)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, "bone", NULL);
  TEST_ASSERT_FALSE(wb_layer_has_picture(layer));
  wb_layer_set_vertex(layer, 0, 1, 1);
  TEST_ASSERT_TRUE(wb_layer_has_picture(layer));
}

static void test_corners_keep_their_order(void)
{
  TEST_ASSERT_NOT_NULL(load_layer("\"cut\": [0, 0, 1, 1], \"shape\": [[1, 5], [2, 6], [3, 7], [4, 8]]"));
  for (int i = 0; i < 4; i++)
  {
    const wb_corner_t corner = wb_layer_get_corner(wb_sprite_get_layer(sprite, "only"), i);
    TEST_ASSERT_EQUAL_FLOAT(1 + i, corner.position.x);
    TEST_ASSERT_EQUAL_FLOAT(1 - (5 + i), corner.position.y); // the image is one pixel high
    TEST_ASSERT_EQUAL_FLOAT(i % 2, corner.uv.u);
    TEST_ASSERT_EQUAL_FLOAT(i / 2, corner.uv.v);
  }
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_layers_are_found_at_any_depth);
  RUN_TEST(test_unit_quad_covers_every_pixel);
  RUN_TEST(test_child_inherits_parent_scale);
  RUN_TEST(test_layers_are_drawn_in_the_order_they_are_added);
  RUN_TEST(test_the_render_order_can_change_between_draws);
  RUN_TEST(test_replacing_selection_clears_child_scale);
  RUN_TEST(test_selections_combine_on_every_layer);
  RUN_TEST(test_a_corner_can_follow_the_parent);
  RUN_TEST(test_matrix_places_things_on_the_bone);
  RUN_TEST(test_reload_preserves_hierarchy_tracks_and_geometry);
  RUN_TEST(test_hidden_layers_stay_hidden_after_a_reload);
  RUN_TEST(test_a_layer_without_a_picture_only_moves_its_children);
  RUN_TEST(test_setting_a_corner_gives_a_layer_a_picture);
  RUN_TEST(test_corners_keep_their_order);
  return UNITY_END();
}
