#include "unity.h"
#include "WithBones_Sprite.h"
#include <stdio.h>
#include <string.h>

static WithBones_Sprite *sprite;
static R_Dictionary *data;

void setUp(void)
{
    sprite = WithBones_Sprite_alloc();
    TEST_ASSERT_NOT_NULL(sprite);
}

void tearDown(void)
{
    if (data) data = R_Dictionary_free(data);
    sprite = WithBones_Sprite_free(sprite);
    TEST_ASSERT_NULL(sprite);
}

static WithBones_Sprite_Layer *add_quad(const char *name, const char *parent)
{
    WithBones_Sprite_Layer *layer = WithBones_Sprite_addLayer(sprite, name, parent);
    TEST_ASSERT_NOT_NULL(layer);
    for (int i = 0; i < 4; i++)
        WithBones_Sprite_Layer_setVertex(layer, i, i % 2, i / 2, WithBones_Sprite_Layer_FollowMode_Independent);
    return layer;
}

static WithBones_Sprite_Animation *add_moving_body(void)
{
    add_quad("body", NULL);
    add_quad("head", "body");
    WithBones_Sprite_Animation *move = WithBones_Sprite_addAnimation(sprite, "move", "body");
    TEST_ASSERT_NOT_NULL(move);
    WithBones_Sprite_Animation_newKeyframe(move, WithBones_Animation_Keyframe_Type_Translation, 0)->x = 0;
    WithBones_Sprite_Animation_newKeyframe(move, WithBones_Animation_Keyframe_Type_Translation, 2)->x = 1;
    return move;
}

static WithBones_Sprite_Mesh *render_mesh(int count)
{
    WithBones_Sprite_Mesh *mesh = WithBones_Sprite_renderToMesh(sprite);
    TEST_ASSERT_NOT_NULL(mesh);
    TEST_ASSERT_EQUAL_INT(count, WithBones_Sprite_Mesh_vertexCount(mesh));
    return mesh;
}

static void test_quad_renders_opaque_pixel(void)
{
    add_quad("body", NULL);
    float pixels[4 * 4 * 4] = {0};
    WithBones_Sprite_renderToData(sprite, pixels, WithBones_Size_Make(4, 4));
    TEST_ASSERT_EQUAL_FLOAT(1, pixels[3]);
}

static void test_layers_require_existing_parent_and_unique_name(void)
{
    add_quad("body", NULL);
    TEST_ASSERT_NULL(WithBones_Sprite_addLayer(sprite, "head", "missing"));
    WithBones_Sprite_Layer *head = add_quad("head", "body");
    TEST_ASSERT_NULL(WithBones_Sprite_addLayer(sprite, "head", NULL));
    TEST_ASSERT_EQUAL_PTR(head, WithBones_Sprite_getLayer(sprite, "head"));
}

static void test_animation_requires_existing_layer_and_unique_track(void)
{
    WithBones_Sprite_Animation *move = add_moving_body();
    TEST_ASSERT_NULL(WithBones_Sprite_addAnimation(sprite, "move", "missing"));
    TEST_ASSERT_NULL(WithBones_Sprite_addAnimation(sprite, "move", "body"));
    TEST_ASSERT_EQUAL_PTR(move, WithBones_Sprite_getAnimation(sprite, "move", "body"));
}

static void test_duration_includes_and_updates_descendant_tracks(void)
{
    WithBones_Sprite_Animation *body = add_moving_body();
    WithBones_Sprite_Animation *head = WithBones_Sprite_addAnimation(sprite, "move", "head");
    TEST_ASSERT_NOT_NULL(head);
    WithBones_Sprite_Animation_setLength(head, 4);
    TEST_ASSERT_EQUAL_FLOAT(4, WithBones_Sprite_getAnimationLength(sprite, "move"));
    WithBones_Sprite_setAnimationLength(sprite, "move", 3);
    TEST_ASSERT_EQUAL_FLOAT(3, WithBones_Sprite_Animation_getLength(head));
    TEST_ASSERT_EQUAL_FLOAT(3, WithBones_Sprite_Animation_getLength(body));
}

static void test_child_inherits_scaled_motion_until_selection_is_removed(void)
{
    add_moving_body();
    WithBones_Sprite_setScale(sprite, 2);
    WithBones_Sprite_addAnimationSelection(sprite, "move", 0.5f);
    WithBones_Sprite_advanceTime(sprite, 0.5f);
    const float *vertices = WithBones_Sprite_Mesh_getVertexBuffer(render_mesh(12));
    TEST_ASSERT_EQUAL_FLOAT(1, vertices[0]);
    TEST_ASSERT_EQUAL_FLOAT(1, vertices[18]);
    TEST_ASSERT_EQUAL_FLOAT(3, vertices[21]);
    WithBones_Sprite_removeAnimationSelection(sprite, "move");
    vertices = WithBones_Sprite_Mesh_getVertexBuffer(render_mesh(12));
    TEST_ASSERT_EQUAL_FLOAT(0, vertices[0]);
}

static void test_reload_orders_children_across_roots(void)
{
    add_moving_body();
    WithBones_Sprite_Animation *track = WithBones_Sprite_addAnimation(sprite, "move", "head");
    TEST_ASSERT_NOT_NULL(track);
    WithBones_Sprite_Animation_newKeyframe(track, WithBones_Animation_Keyframe_Type_Translation, 0)->x = 0.25f;
    WithBones_Sprite_setScale(sprite, 2);
    add_quad("other", NULL);
    data = R_Dictionary_alloc();
    TEST_ASSERT_NOT_NULL(data);
    TEST_ASSERT_TRUE(WithBones_Sprite_toWhit(sprite, data));
    R_Dictionary *body = R_Dictionary_getArrayIndex(data, "layers", 0);
    TEST_ASSERT_NOT_NULL(body);
    R_Dictionary *head = R_Dictionary_getArrayIndex(body, "children", 0);
    TEST_ASSERT_NOT_NULL(head);
    R_Dictionary_setInt(body, "render_order", 12);
    R_Dictionary_setInt(head, "render_order", -2);
    TEST_ASSERT_TRUE(WithBones_Sprite_fromWhit(sprite, data));
    data = R_Dictionary_free(data);
    TEST_ASSERT_NOT_NULL(WithBones_Sprite_getAnimation(sprite, "move", "head"));
    WithBones_Sprite_resetAnimationSelection(sprite, "move");
    WithBones_Sprite_setTime(sprite, 1);
    const float *vertices = WithBones_Sprite_Mesh_getVertexBuffer(render_mesh(18));
    // The head adds its local translation to the body's before scaling.
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(1.5f, vertices[0], "head should draw first");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(0, vertices[18], "other root should draw second");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(1, vertices[36], "body should draw last");
}

static void test_invalid_reload_preserves_existing_layers(void)
{
    add_moving_body();
    TEST_ASSERT_FALSE(WithBones_Sprite_load(sprite, "{layers=[{name='broken';};];};"));
    TEST_ASSERT_NOT_NULL(WithBones_Sprite_getLayer(sprite, "head"));
}

static void test_reset_removes_layers_and_geometry(void)
{
    add_moving_body();
    render_mesh(12);
    WithBones_Sprite_reset(sprite);
    TEST_ASSERT_NULL(WithBones_Sprite_getLayer(sprite, "head"));
    render_mesh(0);
}

static void test_dino_walk_changes_positions_and_preserves_uvs(void)
{
    FILE *input = fopen("viewer/assets/dino.sand", "rb");
    TEST_ASSERT_NOT_NULL(input);
    char text[65536] = {0};
    size_t bytes = fread(text, 1, sizeof(text) - 1, input);
    int complete = feof(input);
    fclose(input);
    TEST_ASSERT_TRUE(bytes > 0 && complete);
    TEST_ASSERT_TRUE(WithBones_Sprite_load(sprite, text));
    TEST_ASSERT_EQUAL_FLOAT(2, WithBones_Sprite_getAnimationLength(sprite, "walk"));
    TEST_ASSERT_EQUAL_FLOAT(1, WithBones_Sprite_getAnimationLength(sprite, "jump"));
    WithBones_Sprite_resetAnimationSelection(sprite, "Base Layout");
    WithBones_Sprite_addAnimationSelection(sprite, "walk", 0);
    WithBones_Sprite_Mesh *mesh = render_mesh(210);
    float pose[210 * 3], uv[210 * 2];
    memcpy(pose, WithBones_Sprite_Mesh_getVertexBuffer(mesh), sizeof(pose));
    memcpy(uv, WithBones_Sprite_Mesh_getTexCoordBuffer(mesh), sizeof(uv));
    WithBones_Sprite_advanceTime(sprite, 0.5f);
    mesh = render_mesh(210);
    TEST_ASSERT_TRUE_MESSAGE(memcmp(pose, WithBones_Sprite_Mesh_getVertexBuffer(mesh), sizeof(pose)) != 0,
                             "Walk pose did not change after half a second");
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(uv, WithBones_Sprite_Mesh_getTexCoordBuffer(mesh), 210 * 2);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_quad_renders_opaque_pixel);
    RUN_TEST(test_layers_require_existing_parent_and_unique_name);
    RUN_TEST(test_animation_requires_existing_layer_and_unique_track);
    RUN_TEST(test_duration_includes_and_updates_descendant_tracks);
    RUN_TEST(test_child_inherits_scaled_motion_until_selection_is_removed);
    RUN_TEST(test_reload_orders_children_across_roots);
    RUN_TEST(test_invalid_reload_preserves_existing_layers);
    RUN_TEST(test_reset_removes_layers_and_geometry);
    RUN_TEST(test_dino_walk_changes_positions_and_preserves_uvs);
    return UNITY_END();
}
