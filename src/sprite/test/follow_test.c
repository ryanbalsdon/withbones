#include "unity.h"
#include <withbones/sprite.h>
#include <string.h>

// A corner can follow another layer's bone, or go halfway between that and its own.

static wb_sprite_t* sprite;

static void add_bone(const char* name, const char* parent, float x, float y)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, name, parent);
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(layer, i, i % 2, i / 2);
  wb_sprite_add_animation(sprite, "pose", name);
  wb_sprite_add_keyframe(sprite, "pose", name,
                         (wb_keyframe_t){.type = WB_KEYFRAME_TYPE_TRANSLATION, .x = x, .y = y});
}

// Every layer is a unit square. The bone sits at (100, 0), and the others around it are
// not all its relatives.
void setUp(void)
{
  sprite = wb_sprite_alloc();
  add_bone("parent", NULL, 0, 0);
  add_bone("bone", "parent", 100, 0);
  add_bone("child", "bone", 0, 10);
  add_bone("grandchild", "child", 0, 20);
  add_bone("stranger", NULL, -40, -60);
  wb_sprite_reset_animation_selection(sprite, "pose");
}

void tearDown(void)
{
  wb_sprite_free(sprite);
}

// The point is where the corner's origin should end up.
static void assert_corner(int corner, float x, float y)
{
  // The parent's 6 vertices come first. Then the bone's four triangles go around its
  // middle, starting with corners 0, 1, middle, 1, 3, middle, 3, 2.
  const int place[] = {0, 1, 7, 4};
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  TEST_ASSERT_EQUAL_INT(6 + 12 + 6 + 6 + 6, wb_mesh_vertex_count(mesh));
  const wb_vertex_t position = wb_mesh_get_positions(mesh)[6 + place[corner]];
  TEST_ASSERT_EQUAL_FLOAT(x + corner % 2, position.x);
  TEST_ASSERT_EQUAL_FLOAT(y + corner / 2, position.y);
}

static void assert_follows(const char* other, bool halfway, float x, float y)
{
  for (int corner = 0; corner < 4; corner++)
  {
    wb_sprite_follow(sprite, "bone", corner, other, halfway);
    assert_corner(corner, x, y);
    wb_sprite_follow(sprite, "bone", corner, NULL, false);
  }
}

static void test_corners_can_follow_any_layer(void)
{
  assert_follows("parent", false, 0, 0);
  assert_follows("child", false, 100, 10);
  assert_follows("grandchild", false, 100, 30);
  assert_follows("stranger", false, -40, -60);
}

static void test_corners_can_go_halfway(void)
{
  assert_follows("parent", true, 50, 0);
  assert_follows("child", true, 100, 5);
  assert_follows("grandchild", true, 100, 15);
  assert_follows("stranger", true, 30, -30);
}

static void test_a_corner_that_follows_nothing_uses_its_own_bone(void)
{
  wb_sprite_follow(sprite, "bone", 2, "child", true);
  wb_sprite_follow(sprite, "bone", 2, NULL, false);
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  TEST_ASSERT_EQUAL_INT(5 * 6, wb_mesh_vertex_count(mesh));
  TEST_ASSERT_EQUAL_FLOAT(100, wb_mesh_get_positions(mesh)[6].x);
}

static void test_only_layers_that_exist_can_follow_or_be_followed(void)
{
  TEST_ASSERT_TRUE(wb_sprite_follow(sprite, "bone", 0, "child", false));
  TEST_ASSERT_FALSE(wb_sprite_follow(sprite, "bone", 0, "missing", false));
  TEST_ASSERT_FALSE(wb_sprite_follow(sprite, "missing", 0, "bone", false));
  TEST_ASSERT_FALSE(wb_sprite_follow(sprite, NULL, 0, "bone", false));
  assert_corner(0, 100, 10); // still follows the child
}

// The grandchild and the stranger come after the bone in the file.
static void test_followed_layers_are_saved_by_name(void)
{
  wb_sprite_follow(sprite, "bone", 0, "grandchild", true);
  wb_sprite_follow(sprite, "bone", 3, "stranger", false);
  char text[8192];
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, sizeof(text)) > 0);
  TEST_ASSERT_NOT_NULL(strstr(text, "\"follows\":{\"upper right\":\"stranger\"}"));
  TEST_ASSERT_NOT_NULL(strstr(text, "\"halfway\":{\"lower left\":\"grandchild\"}"));

  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  wb_sprite_reset_animation_selection(sprite, "pose");
  assert_corner(0, 100, 15);
  assert_corner(3, -40, -60);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_corners_can_follow_any_layer);
  RUN_TEST(test_corners_can_go_halfway);
  RUN_TEST(test_a_corner_that_follows_nothing_uses_its_own_bone);
  RUN_TEST(test_only_layers_that_exist_can_follow_or_be_followed);
  RUN_TEST(test_followed_layers_are_saved_by_name);
  return UNITY_END();
}
