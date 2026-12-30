#include "unity.h"
#include <withbones/edit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Changing sprites the way the editor does.

static wb_sprite_t* sprite;
static char saved[1 << 18], again[1 << 18];

static int find(const char* name)
{
  return wb_sprite_find_layer(sprite, name);
}

static const char* parent_of(const char* name)
{
  int parent = wb_layer_get_parent(wb_sprite_layer_at(sprite, find(name)));
  return parent == WB_NO_LAYER ? "none" : wb_layer_get_name(wb_sprite_layer_at(sprite, parent));
}

static void add_key(const char* animation, const char* layer, int type, float time, float x)
{
  TEST_ASSERT_TRUE(wb_sprite_add_keyframe(
      sprite, animation, layer, (wb_keyframe_t){.type = type, .time = time, .x = x, .y = x, .z = x}));
}

// A body with an arm that has a hand, and a leg. The hand's corner follows the arm.
void setUp(void)
{
  sprite = wb_sprite_alloc();
  wb_sprite_add_layer(sprite, "body", NULL);
  wb_sprite_add_layer(sprite, "arm", "body");
  wb_sprite_add_layer(sprite, "leg", "body");
  wb_sprite_add_layer(sprite, "hand", "arm");
  wb_sprite_follow(sprite, "hand", 0, "arm", true);
  wb_sprite_follow(sprite, "leg", 1, "hand", false);
  const char* names[] = {"body", "arm", "leg", "hand"};
  for (int i = 0; i < 4; i++)
  {
    wb_sprite_add_animation(sprite, "walk", names[i]);
    add_key("walk", names[i], WB_KEYFRAME_TYPE_TRANSLATION, 0, i + 1);
  }
}

void tearDown(void)
{
  sprite = wb_sprite_free(sprite);
}

static float walk_at_start(const char* layer)
{
  return wb_sprite_sample_animation(sprite, "walk", find(layer), WB_KEYFRAME_TYPE_TRANSLATION, 0).x;
}

static void test_sorting_puts_layers_after_their_parents(void)
{
  TEST_ASSERT_TRUE(wb_sprite_sort_layers(sprite));
  TEST_ASSERT_EQUAL_INT(0, find("body"));
  TEST_ASSERT_EQUAL_INT(1, find("arm"));
  TEST_ASSERT_EQUAL_INT(2, find("hand"));
  TEST_ASSERT_EQUAL_INT(3, find("leg"));
  TEST_ASSERT_EQUAL_STRING("arm", parent_of("hand"));
  TEST_ASSERT_EQUAL_INT(find("hand"),
                        wb_layer_get_corner(wb_sprite_layer_at(sprite, find("leg")), 1).follows);
  TEST_ASSERT_EQUAL_FLOAT(3, walk_at_start("leg"));
  TEST_ASSERT_EQUAL_FLOAT(4, walk_at_start("hand"));
}

static void test_moving_a_layer_brings_everything_below_it(void)
{
  TEST_ASSERT_TRUE(wb_sprite_move_layer(sprite, find("arm"), find("leg")));
  TEST_ASSERT_EQUAL_STRING("leg", parent_of("arm"));
  TEST_ASSERT_EQUAL_STRING("arm", parent_of("hand"));
  TEST_ASSERT_TRUE(find("leg") < find("arm"));
  TEST_ASSERT_TRUE(wb_sprite_move_layer(sprite, find("arm"), WB_NO_LAYER));
  TEST_ASSERT_EQUAL_STRING("none", parent_of("arm"));
  TEST_ASSERT_EQUAL_FLOAT(2, walk_at_start("arm"));
}

static void test_a_layer_cannot_go_below_itself(void)
{
  TEST_ASSERT_FALSE(wb_sprite_move_layer(sprite, find("arm"), find("hand")));
  TEST_ASSERT_FALSE(wb_sprite_move_layer(sprite, find("arm"), find("arm")));
  TEST_ASSERT_EQUAL_STRING("body", parent_of("arm"));
}

static void test_removing_a_layer_takes_its_children_and_animations(void)
{
  TEST_ASSERT_TRUE(wb_sprite_remove_layer(sprite, find("arm")));
  TEST_ASSERT_EQUAL_INT(2, wb_sprite_layer_count(sprite));
  TEST_ASSERT_EQUAL_INT(WB_NO_LAYER, find("hand"));
  TEST_ASSERT_EQUAL_INT(WB_NO_LAYER, wb_layer_get_corner(wb_sprite_layer_at(sprite, find("leg")), 1).follows);
  TEST_ASSERT_EQUAL_FLOAT(1, walk_at_start("body"));
  TEST_ASSERT_EQUAL_FLOAT(3, walk_at_start("leg"));
  TEST_ASSERT_TRUE(wb_sprite_remove_layer(sprite, find("body")));
  TEST_ASSERT_EQUAL_INT(0, wb_sprite_layer_count(sprite));
  TEST_ASSERT_EQUAL_INT(0, wb_sprite_animation_count(sprite));
}

static void test_names_stay_unique(void)
{
  TEST_ASSERT_FALSE(wb_sprite_rename_layer(sprite, find("arm"), "leg"));
  TEST_ASSERT_FALSE(wb_sprite_rename_layer(sprite, find("arm"), ""));
  TEST_ASSERT_TRUE(wb_sprite_rename_layer(sprite, find("arm"), "arm"));
  TEST_ASSERT_TRUE(wb_sprite_rename_layer(sprite, find("arm"), "wing"));
  TEST_ASSERT_EQUAL_STRING("wing", parent_of("hand"));

  wb_sprite_add_animation(sprite, "run", "leg");
  TEST_ASSERT_FALSE(wb_sprite_rename_animation(sprite, "run", "walk"));
  // The old name can be the sprite's own copy.
  TEST_ASSERT_TRUE(wb_sprite_rename_animation(sprite, wb_sprite_animation_name(sprite, 0), "stroll"));
  TEST_ASSERT_EQUAL_INT(2, wb_sprite_animation_count(sprite));
  TEST_ASSERT_EQUAL_STRING("stroll", wb_sprite_animation_name(sprite, 0));
  TEST_ASSERT_EQUAL_STRING("run", wb_sprite_animation_name(sprite, 1));
  TEST_ASSERT_EQUAL_INT(1, wb_sprite_keyframe_count(sprite, "stroll", find("hand")));
}

static void test_removing_an_animation_keeps_the_others(void)
{
  wb_sprite_add_animation(sprite, "run", "body");
  add_key("run", "body", WB_KEYFRAME_TYPE_ROTATION, 0, 9);
  wb_sprite_remove_animation(sprite, "walk");
  TEST_ASSERT_EQUAL_INT(1, wb_sprite_animation_count(sprite));
  TEST_ASSERT_EQUAL_INT(1, wb_sprite_keyframe_count(sprite, "run", 0));
  TEST_ASSERT_EQUAL_FLOAT(9, wb_sprite_get_keyframe(sprite, "run", 0, 0).z);
}

static void test_keyframes_can_be_changed_and_removed(void)
{
  add_key("walk", "body", WB_KEYFRAME_TYPE_TRANSLATION, 1, 50);
  int body = find("body");
  TEST_ASSERT_EQUAL_INT(2, wb_sprite_keyframe_count(sprite, "walk", body));
  wb_keyframe_t key = wb_sprite_get_keyframe(sprite, "walk", body, 1);
  key.x = 60;
  wb_sprite_set_keyframe(sprite, "walk", body, 1, key);
  TEST_ASSERT_EQUAL_FLOAT(
      60, wb_sprite_sample_animation(sprite, "walk", body, WB_KEYFRAME_TYPE_TRANSLATION, 1).x);
  wb_sprite_remove_keyframe(sprite, "walk", body, 0);
  TEST_ASSERT_EQUAL_INT(1, wb_sprite_keyframe_count(sprite, "walk", body));
  TEST_ASSERT_EQUAL_FLOAT(0, walk_at_start("body")); // the one that is left is later
  TEST_ASSERT_EQUAL_FLOAT(2, walk_at_start("arm"));
  TEST_ASSERT_EQUAL_FLOAT(4, walk_at_start("hand"));
}

static void assert_times(float a, float b, float c, float d)
{
  const float expected[] = {a, b, c, d};
  int count;
  const wb_keyframe_t* keys = wb_sprite_list_keyframes(sprite, "order", 0, &count);
  TEST_ASSERT_EQUAL_INT(4, count);
  for (int i = 0; i < 4; i++)
    TEST_ASSERT_EQUAL_FLOAT(expected[i], keys[i].time);
}

static void test_keyframes_stay_in_order_of_time(void)
{
  wb_sprite_add_animation(sprite, "order", "body");
  wb_sprite_add_animation(sprite, "order", "arm"); // its keyframes come after, and stay as they are
  add_key("order", "arm", WB_KEYFRAME_TYPE_ROTATION, 0.5f, 7);
  const float times[] = {2, 0, 3, 1};
  for (int i = 0; i < 4; i++)
    add_key("order", "body", WB_KEYFRAME_TYPE_ROTATION, times[i], times[i]);
  assert_times(0, 1, 2, 3);
  wb_keyframe_t key = wb_sprite_get_keyframe(sprite, "order", 0, 0);
  key.time = 2;
  TEST_ASSERT_EQUAL_INT(2, wb_sprite_set_keyframe(sprite, "order", 0, 0, key)); // after the one at 2
  assert_times(1, 2, 2, 3);
  TEST_ASSERT_EQUAL_FLOAT(0, wb_sprite_get_keyframe(sprite, "order", 0, 2).z);
  TEST_ASSERT_EQUAL_INT(
      1, wb_sprite_set_keyframe(sprite, "order", 0, 1, wb_sprite_get_keyframe(sprite, "order", 0, 1)));
  key.time = 0.25f;
  TEST_ASSERT_EQUAL_INT(0, wb_sprite_set_keyframe(sprite, "order", 0, 2, key));
  assert_times(0.25f, 1, 2, 3);
  TEST_ASSERT_EQUAL_FLOAT(7, wb_sprite_get_keyframe(sprite, "order", find("arm"), 0).z);
}

static void test_keyframes_can_be_listed(void)
{
  add_key("walk", "body", WB_KEYFRAME_TYPE_TRANSLATION, 1, 50);
  int count;
  const wb_keyframe_t* keys = wb_sprite_list_keyframes(sprite, "walk", find("body"), &count);
  TEST_ASSERT_EQUAL_INT(2, count);
  TEST_ASSERT_EQUAL_FLOAT(50, keys[1].x);
  // The next layer's are its own.
  keys = wb_sprite_list_keyframes(sprite, "walk", find("arm"), &count);
  TEST_ASSERT_EQUAL_INT(1, count);
  TEST_ASSERT_EQUAL_FLOAT(2, keys[0].x);

  wb_sprite_add_animation(sprite, "run", "arm");
  TEST_ASSERT_NULL(wb_sprite_list_keyframes(sprite, "run", find("arm"), &count));
  TEST_ASSERT_EQUAL_INT(0, count);
  count = 9;
  TEST_ASSERT_NULL(wb_sprite_list_keyframes(sprite, "fly", 0, &count));
  TEST_ASSERT_EQUAL_INT(0, count);
}

static void test_a_layer_knows_which_animations_it_has(void)
{
  wb_sprite_add_animation(sprite, "run", "leg");
  TEST_ASSERT_TRUE(wb_sprite_has_animation(sprite, "run", find("leg")));
  TEST_ASSERT_FALSE(wb_sprite_has_animation(sprite, "run", find("arm")));
  TEST_ASSERT_FALSE(wb_sprite_has_animation(sprite, "fly", find("leg")));
}

static void test_missing_animations_are_empty(void)
{
  TEST_ASSERT_EQUAL_INT(0, wb_sprite_keyframe_count(sprite, "fly", 0));
  TEST_ASSERT_FALSE(wb_sprite_is_animation_looping(sprite, "fly"));
  TEST_ASSERT_EQUAL_FLOAT(1, wb_sprite_sample_animation(sprite, "fly", 0, WB_KEYFRAME_TYPE_SCALE, 0).x);
}

static void test_outlines_match_what_is_drawn(void)
{
  wb_sprite_set_scale(sprite, 2);
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(wb_sprite_layer_at(sprite, find("body")), i, i % 2, i / 2);
  wb_sprite_reset_animation_selection(sprite, "walk");
  wb_sprite_render_to_mesh(sprite);
  wb_point_t corners[4];
  wb_sprite_get_outline(sprite, find("body"), corners);
  TEST_ASSERT_EQUAL_FLOAT(2, corners[0].x); // moved by 1 and then drawn twice as large
  TEST_ASSERT_EQUAL_FLOAT(4, corners[3].y);
  TEST_ASSERT_EQUAL_FLOAT(1, wb_layer_get_movement(wb_sprite_layer_at(sprite, 0), 0).x);
}

// ---- Many random changes ----

static int below(int count)
{
  return rand() % count;
}

static void change_something(int step)
{
  char name[WB_NAME_SIZE];
  int layers = wb_sprite_layer_count(sprite);
  int layer = layers > 0 ? below(layers) : WB_NO_LAYER;
  int parent = layers > 0 ? below(layers + 1) - 1 : WB_NO_LAYER;
  const char* animation = below(2) ? "walk" : "run";
  int keys = wb_sprite_keyframe_count(sprite, animation, layer);
  switch (below(10))
  {
  case 0:
  case 1:
    snprintf(name, sizeof(name), "layer%d", step);
    wb_sprite_add_layer(sprite, name,
                        parent < 0 ? NULL : wb_layer_get_name(wb_sprite_layer_at(sprite, parent)));
    for (int i = 0; i < 4; i++)
      wb_layer_set_vertex(wb_sprite_get_layer(sprite, name), i, below(10), below(10));
    break;
  case 2:
    if (layers > 12) wb_sprite_remove_layer(sprite, layer);
    break;
  case 3:
    if (layers > 0) wb_sprite_move_layer(sprite, layer, parent);
    break;
  case 4:
    if (keys > 0) wb_sprite_remove_keyframe(sprite, animation, layer, below(keys));
    break;
  case 5:
    if (layers > 0) wb_layer_set_z(wb_sprite_layer_at(sprite, layer), below(7) - 3);
    break;
  case 6:
    if (layers > 0 && parent >= 0)
      wb_sprite_follow(sprite, wb_layer_get_name(wb_sprite_layer_at(sprite, layer)), below(4),
                       wb_layer_get_name(wb_sprite_layer_at(sprite, parent)), below(2));
    break;
  case 7:
    if (layers == 0) break;
    wb_layer_set_uv(wb_sprite_layer_at(sprite, layer), below(4), below(5) * 0.25f, below(5) * 0.25f);
    wb_layer_set_layout(wb_sprite_layer_at(sprite, layer),
                        (wb_layout_t){.pivot = wb_point(below(5), below(5)),
                                      .position = wb_point(below(5), below(5)),
                                      .rotation = below(360)});
    break;
  default:
    if (layers == 0) break;
    snprintf(name, sizeof(name), "%s", wb_layer_get_name(wb_sprite_layer_at(sprite, layer)));
    wb_sprite_add_animation(sprite, animation, name);
    add_key(animation, name, below(4) < 3 ? below(3) : WB_KEYFRAME_TYPE_Z, below(5) * 0.25f, below(20));
  }
}

static void test_a_sprite_draws_the_same_after_saving_whatever_was_done_to_it(void)
{
  srand(7);
  for (int step = 0; step < 6000; step++)
  {
    change_something(step);
    if (step % 10 != 0) continue;
    TEST_ASSERT_TRUE(wb_sprite_sort_layers(sprite));
    TEST_ASSERT_TRUE(wb_sprite_save(sprite, saved, sizeof(saved)) > 0);
    wb_sprite_t* copy = wb_sprite_alloc();
    TEST_ASSERT_NOT_NULL(wb_sprite_load(copy, saved));
    TEST_ASSERT_TRUE(wb_sprite_save(copy, again, sizeof(again)) > 0);
    TEST_ASSERT_EQUAL_STRING(saved, again);
    wb_sprite_t* both[] = {sprite, copy};
    for (int i = 0; i < 2; i++)
    {
      wb_sprite_reset_animation_selection(both[i], "walk");
      wb_sprite_add_animation_selection(both[i], "run", 0);
      wb_sprite_set_time(both[i], 0.4f);
      wb_sprite_render_to_mesh(both[i]);
    }
    wb_mesh_t *a = wb_sprite_render_to_mesh(sprite), *b = wb_sprite_render_to_mesh(copy);
    TEST_ASSERT_EQUAL_INT(wb_mesh_vertex_count(a), wb_mesh_vertex_count(b));
    if (wb_mesh_vertex_count(a) > 0)
      TEST_ASSERT_EQUAL_MEMORY(wb_mesh_get_positions(a), wb_mesh_get_positions(b),
                               wb_mesh_vertex_count(a) * sizeof(wb_vertex_t));
    wb_sprite_free(copy);
  }
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_sorting_puts_layers_after_their_parents);
  RUN_TEST(test_moving_a_layer_brings_everything_below_it);
  RUN_TEST(test_a_layer_cannot_go_below_itself);
  RUN_TEST(test_removing_a_layer_takes_its_children_and_animations);
  RUN_TEST(test_names_stay_unique);
  RUN_TEST(test_removing_an_animation_keeps_the_others);
  RUN_TEST(test_keyframes_can_be_changed_and_removed);
  RUN_TEST(test_keyframes_stay_in_order_of_time);
  RUN_TEST(test_keyframes_can_be_listed);
  RUN_TEST(test_a_layer_knows_which_animations_it_has);
  RUN_TEST(test_missing_animations_are_empty);
  RUN_TEST(test_outlines_match_what_is_drawn);
  RUN_TEST(test_a_sprite_draws_the_same_after_saving_whatever_was_done_to_it);
  return UNITY_END();
}
