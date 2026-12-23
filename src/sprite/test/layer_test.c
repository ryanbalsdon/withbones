#include "unity.h"
#include "json_test_helpers.h"
#include <withbones/layer.h>

static wb_layer_t *root, *copy;
static wb_mesh_t *mesh;

static void set_quad(wb_layer_t *layer, float low)
{
    for (int i = 0; i < 4; i++)
        wb_layer_set_vertex(layer, i, i % 2 ? 1 : low, i / 2 ? 1 : low,
                            WB_FOLLOW_MODE_INDEPENDENT);
}

void setUp(void)
{
    root = wb_layer_alloc();
    mesh = wb_mesh_alloc();
    TEST_ASSERT_NOT_NULL(root);
    TEST_ASSERT_NOT_NULL(mesh);
    wb_layer_set_name(root, "parent");
    set_quad(root, 0);
}

void tearDown(void)
{
    if (copy) copy = wb_layer_free(copy);
    root = wb_layer_free(root);
    mesh = wb_mesh_free(mesh);
}

static wb_layer_t *add_child(wb_layer_t *parent, const char *name)
{
    wb_layer_t *child = wb_layer_new_child(parent);
    wb_layer_set_name(child, name);
    set_quad(child, 0.5f);
    return child;
}

static void test_recursive_lookup_and_reset(void)
{
    wb_layer_t *bob = add_child(root, "bob");
    wb_layer_t *billy = add_child(root, "billy");
    wb_layer_t *joe = add_child(root, "joe");
    wb_layer_t *grandchild = add_child(bob, "bob second");

    TEST_ASSERT_EQUAL_PTR(root, wb_layer_find_layer_with_name(root, "parent"));
    TEST_ASSERT_EQUAL_PTR(bob, wb_layer_find_layer_with_name(root, "bob"));
    TEST_ASSERT_EQUAL_PTR(billy, wb_layer_find_layer_with_name(root, "billy"));
    TEST_ASSERT_EQUAL_PTR(joe, wb_layer_find_layer_with_name(root, "joe"));
    TEST_ASSERT_EQUAL_PTR(grandchild, wb_layer_find_layer_with_name(root, "bob second"));
    wb_layer_reset(root);
    TEST_ASSERT_NULL(wb_layer_find_layer_with_name(root, "bob"));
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
    wb_layer_render_to_mesh(root, mesh);
    TEST_ASSERT_EQUAL_INT(6, wb_mesh_vertex_count(mesh));
    assert_quad(wb_mesh_get_vertex_buffer(mesh), 0, 1);

    float pixels[2 * 2 * 4];
    wb_mesh_render_to_data(mesh, pixels, wb_size(2, 2), NULL);
    TEST_ASSERT_EACH_EQUAL_FLOAT(1, pixels, 16);
}

static void add_scale(wb_layer_t *layer, const char *name, float factor)
{
    wb_animation_t *clip = wb_layer_new_animation(layer, name);
    wb_keyframe_t *key =
        wb_animation_new_keyframe(clip, WB_KEYFRAME_TYPE_SCALE, 0);
    key->x = key->y = factor;
}

static void add_animated_child(void)
{
    wb_layer_t *child = add_child(root, "child");
    add_scale(root, "grow", 2);
    add_scale(root, "shrink child", 2);
    add_scale(child, "shrink child", 0.1f);
}

static void assert_pose(wb_layer_t *parent, float parent_high, float child_low, float child_high)
{
    wb_layer_set_time(parent, 0);
    wb_layer_render_to_mesh(parent, mesh);
    TEST_ASSERT_EQUAL_INT(12, wb_mesh_vertex_count(mesh));
    const float *vertices = wb_mesh_get_vertex_buffer(mesh);
    assert_quad(vertices, 0, parent_high);
    assert_quad(vertices + 18, child_low, child_high);
}

static void test_child_inherits_parent_scale(void)
{
    add_animated_child();
    assert_pose(root, 1, 0.5f, 1);
    wb_layer_reset_animation_selection(root, "grow");
    assert_pose(root, 2, 1, 2);
}

static void test_replacing_selection_clears_child_scale(void)
{
    add_animated_child();
    wb_layer_reset_animation_selection(root, "shrink child");
    assert_pose(root, 2, 0.1f, 0.2f);
    wb_layer_reset_animation_selection(root, "grow");
    assert_pose(root, 2, 1, 2);
}

static void test_removing_one_selection_preserves_the_other(void)
{
    add_animated_child();
    wb_layer_reset_animation_selection(root, "grow");
    wb_layer_add_animation_selection(root, "shrink child", 0);
    assert_pose(root, 4, 0.2f, 0.4f);
    wb_layer_remove_animation_selection(root, "grow");
    assert_pose(root, 2, 0.1f, 0.2f);
}

static void test_linked_vertex_uses_immediate_parent_transform(void)
{
    wb_layer_t *child = add_child(root, "child");
    wb_layer_t *tip = add_child(child, "tip");
    add_scale(child, "grow", 2);
    add_scale(tip, "grow", 3);
    wb_layer_set_vertex(tip, 0, 0.5f, 0.5f, WB_FOLLOW_MODE_LINK_PARENT);
    wb_layer_reset_animation_selection(root, "grow");
    wb_layer_advance_time(root, 0.5f);
    wb_layer_render_to_mesh(root, mesh);

    TEST_ASSERT_EQUAL_INT(24, wb_mesh_vertex_count(mesh));
    const float *vertices = wb_mesh_get_vertex_buffer(mesh) + 36;
    const float expected[] = {1, 1, 0, 6, 3, 0};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, vertices, 6);
}

static void test_round_trip_preserves_hierarchy_tracks_and_geometry(void)
{
    add_animated_child();
    copy = wb_layer_alloc();
    ROUND_TRIP(wb_layer, root, copy);
    TEST_ASSERT_EQUAL_PTR(copy, wb_layer_find_layer_with_name(copy, "parent"));
    TEST_ASSERT_NOT_NULL(wb_layer_find_layer_with_name(copy, "child"));
    wb_animation_t *clip = wb_layer_get_animation(copy, "grow");
    TEST_ASSERT_NOT_NULL(clip);
    wb_keyframe_t *key =
        wb_animation_closest_keyframe(clip, WB_KEYFRAME_TYPE_SCALE, 0);
    TEST_ASSERT_NOT_NULL(key);
    TEST_ASSERT_EQUAL_FLOAT(2, key->x);
    TEST_ASSERT_EQUAL_FLOAT(2, key->y);
    wb_layer_reset_animation_selection(copy, "grow");
    wb_layer_add_animation_selection(copy, "shrink child", 0);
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
