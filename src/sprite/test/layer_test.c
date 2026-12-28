#include "unity.h"
#include <withbones/sprite.h>
#include <stdio.h>

// How layers move the layers below them. Each one is a square, so its corners are easy to predict.

static wb_sprite_t* sprite;

static wb_layer_t* add_layer(const char* name, const char* parent, float low)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, name, parent);
  TEST_ASSERT_NOT_NULL(layer);
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(layer, i, i % 2 ? 1 : low, i / 2 ? 1 : low, WB_FOLLOW_MODE_INDEPENDENT);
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
  wb_layer_t* bob = add_layer("bob", "parent", 0.5f);
  wb_layer_t* billy = add_layer("billy", "parent", 0.5f);
  wb_layer_t* grandchild = add_layer("bob second", "bob", 0.5f);
  TEST_ASSERT_EQUAL_PTR(bob, wb_sprite_get_layer(sprite, "bob"));
  TEST_ASSERT_EQUAL_PTR(billy, wb_sprite_get_layer(sprite, "billy"));
  TEST_ASSERT_EQUAL_PTR(grandchild, wb_sprite_get_layer(sprite, "bob second"));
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
  wb_animation_t* clip = wb_sprite_add_animation(sprite, name, layer);
  wb_keyframe_t* key = wb_animation_new_keyframe(clip, WB_KEYFRAME_TYPE_SCALE, 0);
  key->x = key->y = factor;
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

static void test_linked_vertex_uses_immediate_parent_transform(void)
{
  add_layer("child", "parent", 0.5f);
  wb_layer_t* tip = add_layer("tip", "child", 0.5f);
  add_scale("child", "grow", 2);
  add_scale("tip", "grow", 3);
  wb_layer_set_vertex(tip, 0, 0.5f, 0.5f, WB_FOLLOW_MODE_LINK_PARENT);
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
  snprintf(text, sizeof(text),
           "{\"scale\": 1, \"layers\": [{\"name\": \"only\", \"animation_controller\": {}, %s}]}", details);
  return wb_sprite_load(sprite, text);
}

static void test_hidden_layers_stay_hidden_after_a_reload(void)
{
  TEST_ASSERT_NOT_NULL(load_layer("\"hidden\": 1, \"vertices\": [{\"x\": 1}]"));
  TEST_ASSERT_EQUAL_INT(0, wb_mesh_vertex_count(wb_sprite_render_to_mesh(sprite)));
  char text[1024];
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, sizeof(text)) > 0);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  TEST_ASSERT_EQUAL_INT(0, wb_mesh_vertex_count(wb_sprite_render_to_mesh(sprite)));
}

static void test_extra_corners_are_ignored(void)
{
  TEST_ASSERT_NOT_NULL(load_layer("\"vertices\": [{\"x\": 1}, {\"x\": 2}, {\"x\": 3}, {\"x\": 4}, "
                                  "{\"follow_mode\": 99}]"));
  wb_rect_t bounds = wb_mesh_bounds(wb_sprite_render_to_mesh(sprite));
  TEST_ASSERT_EQUAL_FLOAT(1, bounds.origin.x);
  TEST_ASSERT_EQUAL_FLOAT(3, bounds.size.width);
}

static void test_the_first_unknown_follow_mode_is_rejected(void)
{
  char details[64];
  snprintf(details, sizeof(details), "\"vertices\": [{\"follow_mode\": %d}]", WB_FOLLOW_MODE_COUNT);
  TEST_ASSERT_NULL(load_layer(details));
  snprintf(details, sizeof(details), "\"vertices\": [{\"follow_mode\": %d}]", WB_FOLLOW_MODE_COUNT - 1);
  TEST_ASSERT_NOT_NULL(load_layer(details));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_layers_are_found_at_any_depth);
  RUN_TEST(test_unit_quad_covers_every_pixel);
  RUN_TEST(test_child_inherits_parent_scale);
  RUN_TEST(test_replacing_selection_clears_child_scale);
  RUN_TEST(test_selections_combine_on_every_layer);
  RUN_TEST(test_linked_vertex_uses_immediate_parent_transform);
  RUN_TEST(test_matrix_places_things_on_the_bone);
  RUN_TEST(test_reload_preserves_hierarchy_tracks_and_geometry);
  RUN_TEST(test_hidden_layers_stay_hidden_after_a_reload);
  RUN_TEST(test_extra_corners_are_ignored);
  RUN_TEST(test_the_first_unknown_follow_mode_is_rejected);
  return UNITY_END();
}
