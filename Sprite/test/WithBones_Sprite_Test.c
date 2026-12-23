#include "unity.h"
#include "../../internal/WithBones_JSON.h"
#include "WithBones_Sprite.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static WithBones_Sprite *sprite;
static char text[65536], saved[65536];

void setUp(void)
{
    sprite = WithBones_Sprite_alloc();
    TEST_ASSERT_NOT_NULL(sprite);
}

void tearDown(void)
{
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

static void test_software_rendering_ignores_scale(void)
{
    add_quad("body", NULL);
    WithBones_Sprite_setScale(sprite, 0.01f);
    float pixels[4 * 4 * 4];
    WithBones_Sprite_renderToData(sprite, pixels, WithBones_Size_Make(4, 4));
    TEST_ASSERT_EACH_EQUAL_FLOAT(1, pixels, 4 * 4 * 4);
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
    size_t length = WithBones_Sprite_save(sprite, saved, sizeof(saved));
    TEST_ASSERT_TRUE(length > 0);
    yyjson_doc *parsed = yyjson_read(saved, length, 0);
    yyjson_mut_doc *doc = yyjson_doc_mut_copy(parsed, NULL);
    yyjson_mut_val *body = yyjson_mut_arr_get(yyjson_mut_obj_get(yyjson_mut_doc_get_root(doc), "layers"), 0);
    yyjson_mut_val *head = yyjson_mut_arr_get(yyjson_mut_obj_get(body, "children"), 0);
    TEST_ASSERT_TRUE(yyjson_mut_set_int(yyjson_mut_obj_get(body, "render_order"), 12));
    TEST_ASSERT_TRUE(yyjson_mut_set_int(yyjson_mut_obj_get(head, "render_order"), -2));
    TEST_ASSERT_TRUE(yyjson_mut_write_buf(saved, sizeof(saved), doc, 0, NULL) > 0);
    yyjson_mut_doc_free(doc);
    yyjson_doc_free(parsed);
    TEST_ASSERT_TRUE(WithBones_Sprite_load(sprite, saved));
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
    const char *invalid[] = {
        "", "{", "[]", "{}", "{\"layers\": []}",
        "{layers=[{name='old format'; animation_controller={};};];};",
        "{\"layers\": [{\"name\": \"no controller\"}]}",
        "{\"layers\": [{\"name\": 1, \"animation_controller\": {}}]}",
        "{\"name\": \"bad mode\", \"animation_controller\": {}, \"vertices\": [{\"follow_mode\": 99}]}",
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(*invalid); i++) {
        TEST_ASSERT_NULL_MESSAGE(WithBones_Sprite_load(sprite, invalid[i]), invalid[i]);
        TEST_ASSERT_NOT_NULL(WithBones_Sprite_getLayer(sprite, "head"));
    }
}

static void test_reset_removes_layers_and_geometry(void)
{
    add_moving_body();
    render_mesh(12);
    WithBones_Sprite_reset(sprite);
    TEST_ASSERT_NULL(WithBones_Sprite_getLayer(sprite, "head"));
    render_mesh(0);
}

static void load_dino(void)
{
    FILE *input = fopen("viewer/viewer-shared/assets/dino.json", "rb");
    TEST_ASSERT_NOT_NULL(input);
    size_t bytes = fread(text, 1, sizeof(text) - 1, input);
    text[bytes] = 0;
    int complete = feof(input);
    fclose(input);
    TEST_ASSERT_TRUE(bytes > 0 && complete);
    TEST_ASSERT_TRUE(WithBones_Sprite_load(sprite, text));
}

static void test_dino_walk_changes_positions_and_preserves_uvs(void)
{
    load_dino();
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

static void test_layer_growth_preserves_pointers_and_copies_names(void)
{
    WithBones_Sprite_Layer *body = add_quad("body", NULL);
    WithBones_Sprite_Layer *head = add_quad("head", "body");
    char name[32];
    for (int i = 0; i < 20; i++) {
        snprintf(name, sizeof(name), "root%d", i);
        add_quad(name, NULL);
        snprintf(name, sizeof(name), "child%d", i);
        add_quad(name, "body");
    }
    TEST_ASSERT_EQUAL_PTR(body, WithBones_Sprite_getLayer(sprite, "body"));
    TEST_ASSERT_EQUAL_PTR(head, WithBones_Sprite_getLayer(sprite, "head"));
    TEST_ASSERT_NOT_NULL(WithBones_Sprite_getLayer(sprite, "root0"));
    TEST_ASSERT_NOT_NULL(WithBones_Sprite_getLayer(sprite, "child0"));

    WithBones_Sprite_reset(sprite);
    TEST_ASSERT_NULL(WithBones_Sprite_getLayer(sprite, "child0"));
    add_quad("body", NULL);
    render_mesh(6);
}

static void test_dino_survives_save_and_reload_exactly(void)
{
    load_dino();
    size_t length = WithBones_Sprite_save(sprite, text, sizeof(text));
    TEST_ASSERT_TRUE(length > 0);
    TEST_ASSERT_EQUAL_size_t(strlen(text), length);
    WithBones_Sprite_resetAnimationSelection(sprite, "run");
    WithBones_Sprite_setTime(sprite, 0.7f);
    float pose[210 * 3];
    memcpy(pose, WithBones_Sprite_Mesh_getVertexBuffer(render_mesh(210)), sizeof(pose));

    TEST_ASSERT_TRUE(WithBones_Sprite_load(sprite, text));
    TEST_ASSERT_EQUAL_size_t(length, WithBones_Sprite_save(sprite, saved, sizeof(saved)));
    TEST_ASSERT_EQUAL_STRING(text, saved);
    WithBones_Sprite_resetAnimationSelection(sprite, "run");
    WithBones_Sprite_setTime(sprite, 0.7f);
    TEST_ASSERT_EQUAL_MEMORY(pose, WithBones_Sprite_Mesh_getVertexBuffer(render_mesh(210)), sizeof(pose));
}

// Try every size up to the spare room promised in the header. The document's scratch memory is
// based on the buffer size, so this also checks that it never runs out first.
static void test_save_needs_only_a_little_spare_room(void)
{
    add_moving_body();
    size_t length = WithBones_Sprite_save(sprite, text, sizeof(text));
    TEST_ASSERT_TRUE(length > 0);
    const size_t enough = length + 1024;
    for (size_t size = 1; size <= enough; size++) {
        memset(saved, 'x', sizeof(saved));
        size_t result = WithBones_Sprite_save(sprite, saved, size);
        TEST_ASSERT_EQUAL_CHAR('x', saved[size]);
        if (size <= length || !result) {
            TEST_ASSERT_EQUAL_size_t(0, result);
            TEST_ASSERT_EQUAL_STRING("", saved);
        } else {
            TEST_ASSERT_EQUAL_STRING(text, saved);
        }
        if (size == enough) TEST_ASSERT_EQUAL_size_t(length, result);
    }
}

static void test_save_rejects_values_json_cannot_hold(void)
{
    add_moving_body();
    WithBones_Sprite_setScale(sprite, NAN);
    TEST_ASSERT_EQUAL_size_t(0, WithBones_Sprite_save(sprite, saved, sizeof(saved)));
    WithBones_Sprite_setScale(sprite, 1);
    WithBones_Sprite_Layer_setName(WithBones_Sprite_getLayer(sprite, "head"), "\xff");
    TEST_ASSERT_EQUAL_size_t(0, WithBones_Sprite_save(sprite, saved, sizeof(saved)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_quad_renders_opaque_pixel);
    RUN_TEST(test_software_rendering_ignores_scale);
    RUN_TEST(test_layers_require_existing_parent_and_unique_name);
    RUN_TEST(test_animation_requires_existing_layer_and_unique_track);
    RUN_TEST(test_duration_includes_and_updates_descendant_tracks);
    RUN_TEST(test_child_inherits_scaled_motion_until_selection_is_removed);
    RUN_TEST(test_reload_orders_children_across_roots);
    RUN_TEST(test_invalid_reload_preserves_existing_layers);
    RUN_TEST(test_reset_removes_layers_and_geometry);
    RUN_TEST(test_dino_walk_changes_positions_and_preserves_uvs);
    RUN_TEST(test_dino_survives_save_and_reload_exactly);
    RUN_TEST(test_save_needs_only_a_little_spare_room);
    RUN_TEST(test_save_rejects_values_json_cannot_hold);
    RUN_TEST(test_layer_growth_preserves_pointers_and_copies_names);
    return UNITY_END();
}
