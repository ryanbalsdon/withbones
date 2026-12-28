#include "unity.h"
#include <withbones/sprite.h>

// A corner can stick to its own bone, or to a bone next to it, which is called
// linking. A corner that follows a bone goes halfway between that and its own.

static wb_sprite_t* sprite;

static wb_layer_t* add_bone(const char* name, const char* parent, float x, float y)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, name, parent);
  wb_animation_t* pose = wb_sprite_add_animation(sprite, "pose", name);
  wb_keyframe_t* key = wb_animation_new_keyframe(pose, WB_KEYFRAME_TYPE_TRANSLATION, 0);
  key->x = x;
  key->y = y;
  return layer;
}

void setUp(void)
{
}

void tearDown(void)
{
}

// The bone sits at (100, 0) and its children are above it, at 10, 20, 40 and 80.
static wb_layer_t* build_bones(int children)
{
  const char* names[] = {"child 0", "child 1", "child 2", "child 3"};
  sprite = wb_sprite_alloc();
  add_bone("parent", NULL, 0, 0);
  wb_layer_t* bone = add_bone("bone", "parent", 100, 0);
  for (int i = 0; i < children; i++)
    add_bone(names[i], "bone", 0, 10 << i);
  wb_sprite_reset_animation_selection(sprite, "pose");
  return bone;
}

// Tries the mode on each corner of the bone's unit square in turn. The point is
// where the corner's origin should end up.
static void assert_mode(wb_follow_mode_t mode, int children, float x, float y)
{
  wb_layer_t* bone = build_bones(children);
  for (int corner = 0; corner < 4; corner++)
  {
    for (int i = 0; i < 4; i++)
      wb_layer_set_vertex(bone, i, i % 2, i / 2, i == corner ? mode : WB_FOLLOW_MODE_INDEPENDENT);
    wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);

    // The parent's 6 vertices come first. Then the bone's four triangles go
    // around its middle, starting with corners 0, 1, middle, 1, 3, middle, 3, 2.
    const int place[] = {0, 1, 7, 4};
    TEST_ASSERT_EQUAL_INT(6 + 12 + 6 * children, wb_mesh_vertex_count(mesh));
    const float* position = wb_mesh_get_positions(mesh)[6 + place[corner]].data;
    TEST_ASSERT_EQUAL_FLOAT(x + corner % 2, position[0]);
    TEST_ASSERT_EQUAL_FLOAT(y + corner / 2, position[1]);
  }
  wb_sprite_free(sprite);
}

static void test_linked_corners_stick_to_the_other_bone(void)
{
  assert_mode(WB_FOLLOW_MODE_LINK_PARENT, 0, 0, 0);
  assert_mode(WB_FOLLOW_MODE_LINK_CHILD0, 1, 100, 10);
  assert_mode(WB_FOLLOW_MODE_LINK_CHILD1, 2, 100, 20);
  assert_mode(WB_FOLLOW_MODE_LINK_CHILD2, 3, 100, 40);
  assert_mode(WB_FOLLOW_MODE_LINK_CHILD3, 4, 100, 80);
}

static void test_following_corners_go_halfway(void)
{
  assert_mode(WB_FOLLOW_MODE_FOLLOW_PARENT, 0, 50, 0);
  assert_mode(WB_FOLLOW_MODE_FOLLOW_CHILD0, 1, 100, 5);
  assert_mode(WB_FOLLOW_MODE_FOLLOW_CHILD1, 2, 100, 10);
  assert_mode(WB_FOLLOW_MODE_FOLLOW_CHILD2, 3, 100, 20);
  assert_mode(WB_FOLLOW_MODE_FOLLOW_CHILD3, 4, 100, 40);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_linked_corners_stick_to_the_other_bone);
  RUN_TEST(test_following_corners_go_halfway);
  return UNITY_END();
}
