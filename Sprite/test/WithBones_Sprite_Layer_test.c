#include "unity.h"
#include "WithBones_Sprite_Layer.h"

typedef WithBones_Sprite_Layer Layer;
static Layer *root, *copy;
static WithBones_Sprite_Mesh *mesh;
static R_Dictionary *data;

static void set_quad(Layer *layer, float low)
{
    for (int i = 0; i < 4; i++)
        WithBones_Sprite_Layer_setVertex(layer, i, i % 2 ? 1 : low, i / 2 ? 1 : low,
                                         WithBones_Sprite_Layer_FollowMode_Independent);
}

void setUp(void)
{
    root = WithBones_Sprite_Layer_alloc();
    mesh = WithBones_Sprite_Mesh_alloc();
    TEST_ASSERT_NOT_NULL(root);
    TEST_ASSERT_NOT_NULL(mesh);
    WithBones_Sprite_Layer_setName(root, "parent");
    set_quad(root, 0);
}

void tearDown(void)
{
    if (data) data = R_Dictionary_free(data);
    if (copy) copy = WithBones_Sprite_Layer_free(copy);
    root = WithBones_Sprite_Layer_free(root);
    mesh = WithBones_Sprite_Mesh_free(mesh);
}

static Layer *add_child(Layer *parent, const char *name)
{
    Layer *child = WithBones_Sprite_Layer_newChild(parent);
    WithBones_Sprite_Layer_setName(child, name);
    set_quad(child, 0.5f);
    return child;
}

static void test_recursive_lookup_and_reset(void)
{
    Layer *bob = add_child(root, "bob");
    Layer *billy = add_child(root, "billy");
    Layer *joe = add_child(root, "joe");
    Layer *grandchild = add_child(bob, "bob second");

    TEST_ASSERT_EQUAL_PTR(root, WithBones_Sprite_Layer_findLayerWithName(root, "parent"));
    TEST_ASSERT_EQUAL_PTR(bob, WithBones_Sprite_Layer_findLayerWithName(root, "bob"));
    TEST_ASSERT_EQUAL_PTR(billy, WithBones_Sprite_Layer_findLayerWithName(root, "billy"));
    TEST_ASSERT_EQUAL_PTR(joe, WithBones_Sprite_Layer_findLayerWithName(root, "joe"));
    TEST_ASSERT_EQUAL_PTR(grandchild, WithBones_Sprite_Layer_findLayerWithName(root, "bob second"));
    WithBones_Sprite_Layer_reset(root);
    TEST_ASSERT_NULL(WithBones_Sprite_Layer_findLayerWithName(root, "bob"));
}

static void assert_quad(const float *xyz, float low, float high)
{
    const float expected[] = {
        low, low, 0,  high, low, 0,   high, high, 0,
        low, low, 0,  high, high, 0,  low, high, 0
    };
    TEST_ASSERT_FLOAT_ARRAY_WITHIN(1e-6f, expected, xyz, 18);
}

static void test_unit_quad_covers_every_pixel(void)
{
    WithBones_Sprite_Layer_renderToMesh(root, mesh);
    TEST_ASSERT_EQUAL_INT(6, WithBones_Sprite_Mesh_vertexCount(mesh));
    assert_quad(WithBones_Sprite_Mesh_getVertexBuffer(mesh), 0, 1);

    float pixels[2 * 2 * 4];
    WithBones_Sprite_Mesh_renderToData(mesh, pixels, WithBones_Size_Make(2, 2), NULL);
    TEST_ASSERT_EACH_EQUAL_FLOAT(1, pixels, 16);
}

static void add_scale(Layer *layer, const char *name, float factor)
{
    WithBones_Sprite_Animation *clip = WithBones_Sprite_Layer_newAnimation(layer, name);
    WithBones_Sprite_Animation_Keyframe *key =
        WithBones_Sprite_Animation_newKeyframe(clip, WithBones_Animation_Keyframe_Type_Scale, 0);
    key->x = key->y = factor;
}

static void add_animated_child(void)
{
    Layer *child = add_child(root, "child");
    add_scale(root, "grow", 2);
    add_scale(root, "shrink child", 2);
    add_scale(child, "shrink child", 0.1f);
}

static void assert_pose(Layer *parent, float parentHigh, float childLow, float childHigh)
{
    WithBones_Sprite_Layer_setTime(parent, 0);
    WithBones_Sprite_Layer_renderToMesh(parent, mesh);
    TEST_ASSERT_EQUAL_INT(12, WithBones_Sprite_Mesh_vertexCount(mesh));
    const float *vertices = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
    assert_quad(vertices, 0, parentHigh);
    assert_quad(vertices + 18, childLow, childHigh);
}

static void test_child_inherits_parent_scale(void)
{
    add_animated_child();
    assert_pose(root, 1, 0.5f, 1);
    WithBones_Sprite_Layer_resetAnimationSelection(root, "grow");
    assert_pose(root, 2, 1, 2);
}

static void test_replacing_selection_clears_child_scale(void)
{
    add_animated_child();
    WithBones_Sprite_Layer_resetAnimationSelection(root, "shrink child");
    assert_pose(root, 2, 0.1f, 0.2f);
    WithBones_Sprite_Layer_resetAnimationSelection(root, "grow");
    assert_pose(root, 2, 1, 2);
}

static void test_removing_one_selection_preserves_the_other(void)
{
    add_animated_child();
    WithBones_Sprite_Layer_resetAnimationSelection(root, "grow");
    WithBones_Sprite_Layer_addAnimationSelection(root, "shrink child", 0);
    assert_pose(root, 4, 0.2f, 0.4f);
    WithBones_Sprite_Layer_removeAnimationSelection(root, "grow");
    assert_pose(root, 2, 0.1f, 0.2f);
}

static void test_linked_vertex_uses_immediate_parent_transform(void)
{
    Layer *child = add_child(root, "child");
    Layer *tip = add_child(child, "tip");
    add_scale(child, "grow", 2);
    add_scale(tip, "grow", 3);
    WithBones_Sprite_Layer_setVertex(tip, 0, 0.5f, 0.5f, WithBones_Sprite_Layer_FollowMode_LinkParent);
    WithBones_Sprite_Layer_resetAnimationSelection(root, "grow");
    WithBones_Sprite_Layer_advanceTime(root, 0.5f);
    WithBones_Sprite_Layer_renderToMesh(root, mesh);

    TEST_ASSERT_EQUAL_INT(24, WithBones_Sprite_Mesh_vertexCount(mesh));
    const float *vertices = WithBones_Sprite_Mesh_getVertexBuffer(mesh) + 36;
    const float expected[] = {1, 1, 0, 6, 3, 0};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, vertices, 6);
}

static void test_round_trip_preserves_hierarchy_tracks_and_geometry(void)
{
    add_animated_child();
    data = R_Dictionary_alloc();
    copy = WithBones_Sprite_Layer_alloc();
    TEST_ASSERT_EQUAL_PTR(data, WithBones_Sprite_Layer_toWhit(root, data));
    TEST_ASSERT_EQUAL_PTR(copy, WithBones_Sprite_Layer_fromWhit(copy, data));
    TEST_ASSERT_EQUAL_PTR(copy, WithBones_Sprite_Layer_findLayerWithName(copy, "parent"));
    TEST_ASSERT_NOT_NULL(WithBones_Sprite_Layer_findLayerWithName(copy, "child"));
    WithBones_Sprite_Animation *clip = WithBones_Sprite_Layer_getAnimation(copy, "grow");
    TEST_ASSERT_NOT_NULL(clip);
    WithBones_Sprite_Animation_Keyframe *key =
        WithBones_Sprite_Animation_closestKeyframe(clip, WithBones_Animation_Keyframe_Type_Scale, 0);
    TEST_ASSERT_NOT_NULL(key);
    TEST_ASSERT_EQUAL_FLOAT(2, key->x);
    TEST_ASSERT_EQUAL_FLOAT(2, key->y);
    WithBones_Sprite_Layer_resetAnimationSelection(copy, "grow");
    WithBones_Sprite_Layer_addAnimationSelection(copy, "shrink child", 0);
    assert_pose(copy, 4, 0.2f, 0.4f);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_recursive_lookup_and_reset);
    RUN_TEST(test_unit_quad_covers_every_pixel);
    RUN_TEST(test_child_inherits_parent_scale);
    RUN_TEST(test_replacing_selection_clears_child_scale);
    RUN_TEST(test_removing_one_selection_preserves_the_other);
    RUN_TEST(test_linked_vertex_uses_immediate_parent_transform);
    RUN_TEST(test_round_trip_preserves_hierarchy_tracks_and_geometry);
    return UNITY_END();
}
