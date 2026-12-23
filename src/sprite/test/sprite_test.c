#include "unity.h"
#include "json.h"
#include <withbones/sprite.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static wb_sprite_t *sprite;
static char text[65536], saved[65536];

void setUp(void)
{
    sprite = wb_sprite_alloc();
    TEST_ASSERT_NOT_NULL(sprite);
}

void tearDown(void)
{
    sprite = wb_sprite_free(sprite);
    TEST_ASSERT_NULL(sprite);
}

static wb_layer_t *add_quad(const char *name, const char *parent)
{
    wb_layer_t *layer = wb_sprite_add_layer(sprite, name, parent);
    TEST_ASSERT_NOT_NULL(layer);
    for (int i = 0; i < 4; i++)
        wb_layer_set_vertex(layer, i, i % 2, i / 2, WB_FOLLOW_MODE_INDEPENDENT);
    return layer;
}

static wb_animation_t *add_moving_body(void)
{
    add_quad("body", NULL);
    add_quad("head", "body");
    wb_animation_t *move = wb_sprite_add_animation(sprite, "move", "body");
    TEST_ASSERT_NOT_NULL(move);
    wb_animation_new_keyframe(move, WB_KEYFRAME_TYPE_TRANSLATION, 0)->x = 0;
    wb_animation_new_keyframe(move, WB_KEYFRAME_TYPE_TRANSLATION, 2)->x = 1;
    return move;
}

static wb_mesh_t *render_mesh(int count)
{
    wb_mesh_t *mesh = wb_sprite_render_to_mesh(sprite);
    TEST_ASSERT_NOT_NULL(mesh);
    TEST_ASSERT_EQUAL_INT(count, wb_mesh_vertex_count(mesh));
    return mesh;
}

static void test_quad_renders_opaque_pixel(void)
{
    add_quad("body", NULL);
    float pixels[4 * 4 * 4] = {0};
    wb_sprite_render_to_data(sprite, pixels, wb_size(4, 4));
    TEST_ASSERT_EQUAL_FLOAT(1, pixels[3]);
}

static void test_software_rendering_ignores_scale(void)
{
    add_quad("body", NULL);
    wb_sprite_set_scale(sprite, 0.01f);
    float pixels[4 * 4 * 4];
    wb_sprite_render_to_data(sprite, pixels, wb_size(4, 4));
    TEST_ASSERT_EACH_EQUAL_FLOAT(1, pixels, 4 * 4 * 4);
}

static void test_layers_require_existing_parent_and_unique_name(void)
{
    add_quad("body", NULL);
    TEST_ASSERT_NULL(wb_sprite_add_layer(sprite, "head", "missing"));
    wb_layer_t *head = add_quad("head", "body");
    TEST_ASSERT_NULL(wb_sprite_add_layer(sprite, "head", NULL));
    TEST_ASSERT_EQUAL_PTR(head, wb_sprite_get_layer(sprite, "head"));
}

static void test_animation_requires_existing_layer_and_unique_track(void)
{
    wb_animation_t *move = add_moving_body();
    TEST_ASSERT_NULL(wb_sprite_add_animation(sprite, "move", "missing"));
    TEST_ASSERT_NULL(wb_sprite_add_animation(sprite, "move", "body"));
    TEST_ASSERT_EQUAL_PTR(move, wb_sprite_get_animation(sprite, "move", "body"));
}

static void test_duration_includes_and_updates_descendant_tracks(void)
{
    wb_animation_t *body = add_moving_body();
    wb_animation_t *head = wb_sprite_add_animation(sprite, "move", "head");
    TEST_ASSERT_NOT_NULL(head);
    wb_animation_set_length(head, 4);
    TEST_ASSERT_EQUAL_FLOAT(4, wb_sprite_get_animation_length(sprite, "move"));
    wb_sprite_set_animation_length(sprite, "move", 3);
    TEST_ASSERT_EQUAL_FLOAT(3, wb_animation_get_length(head));
    TEST_ASSERT_EQUAL_FLOAT(3, wb_animation_get_length(body));
}

static void test_child_inherits_scaled_motion_until_selection_is_removed(void)
{
    add_moving_body();
    wb_sprite_set_scale(sprite, 2);
    wb_sprite_add_animation_selection(sprite, "move", 0.5f);
    wb_sprite_advance_time(sprite, 0.5f);
    const float *vertices = wb_mesh_get_vertex_buffer(render_mesh(12));
    TEST_ASSERT_EQUAL_FLOAT(1, vertices[0]);
    TEST_ASSERT_EQUAL_FLOAT(1, vertices[18]);
    TEST_ASSERT_EQUAL_FLOAT(3, vertices[21]);
    wb_sprite_remove_animation_selection(sprite, "move");
    vertices = wb_mesh_get_vertex_buffer(render_mesh(12));
    TEST_ASSERT_EQUAL_FLOAT(0, vertices[0]);
}

static void test_reload_orders_children_across_roots(void)
{
    add_moving_body();
    wb_animation_t *track = wb_sprite_add_animation(sprite, "move", "head");
    TEST_ASSERT_NOT_NULL(track);
    wb_animation_new_keyframe(track, WB_KEYFRAME_TYPE_TRANSLATION, 0)->x = 0.25f;
    wb_sprite_set_scale(sprite, 2);
    add_quad("other", NULL);
    size_t length = wb_sprite_save(sprite, saved, sizeof(saved));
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
    TEST_ASSERT_TRUE(wb_sprite_load(sprite, saved));
    TEST_ASSERT_NOT_NULL(wb_sprite_get_animation(sprite, "move", "head"));
    wb_sprite_reset_animation_selection(sprite, "move");
    wb_sprite_set_time(sprite, 1);
    const float *vertices = wb_mesh_get_vertex_buffer(render_mesh(18));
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
        TEST_ASSERT_NULL_MESSAGE(wb_sprite_load(sprite, invalid[i]), invalid[i]);
        TEST_ASSERT_NOT_NULL(wb_sprite_get_layer(sprite, "head"));
    }
}

static void test_reset_removes_layers_and_geometry(void)
{
    add_moving_body();
    render_mesh(12);
    wb_sprite_reset(sprite);
    TEST_ASSERT_NULL(wb_sprite_get_layer(sprite, "head"));
    render_mesh(0);
}

static void load_dino(void)
{
    FILE *input = fopen("viewer/shared/assets/dino.json", "rb");
    TEST_ASSERT_NOT_NULL(input);
    size_t bytes = fread(text, 1, sizeof(text) - 1, input);
    text[bytes] = 0;
    int complete = feof(input);
    fclose(input);
    TEST_ASSERT_TRUE(bytes > 0 && complete);
    TEST_ASSERT_TRUE(wb_sprite_load(sprite, text));
}

static void test_dino_walk_changes_positions_and_preserves_uvs(void)
{
    load_dino();
    TEST_ASSERT_EQUAL_FLOAT(2, wb_sprite_get_animation_length(sprite, "walk"));
    TEST_ASSERT_EQUAL_FLOAT(1, wb_sprite_get_animation_length(sprite, "jump"));
    wb_sprite_reset_animation_selection(sprite, "Base Layout");
    wb_sprite_add_animation_selection(sprite, "walk", 0);
    wb_mesh_t *mesh = render_mesh(210);
    float pose[210 * 3], uv[210 * 2];
    memcpy(pose, wb_mesh_get_vertex_buffer(mesh), sizeof(pose));
    memcpy(uv, wb_mesh_get_tex_coord_buffer(mesh), sizeof(uv));
    wb_sprite_advance_time(sprite, 0.5f);
    mesh = render_mesh(210);
    TEST_ASSERT_TRUE_MESSAGE(memcmp(pose, wb_mesh_get_vertex_buffer(mesh), sizeof(pose)) != 0,
                             "Walk pose did not change after half a second");
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(uv, wb_mesh_get_tex_coord_buffer(mesh), 210 * 2);
}

static void test_layer_growth_preserves_pointers_and_copies_names(void)
{
    wb_layer_t *body = add_quad("body", NULL);
    wb_layer_t *head = add_quad("head", "body");
    char name[32];
    for (int i = 0; i < 20; i++) {
        snprintf(name, sizeof(name), "root%d", i);
        add_quad(name, NULL);
        snprintf(name, sizeof(name), "child%d", i);
        add_quad(name, "body");
    }
    TEST_ASSERT_EQUAL_PTR(body, wb_sprite_get_layer(sprite, "body"));
    TEST_ASSERT_EQUAL_PTR(head, wb_sprite_get_layer(sprite, "head"));
    TEST_ASSERT_NOT_NULL(wb_sprite_get_layer(sprite, "root0"));
    TEST_ASSERT_NOT_NULL(wb_sprite_get_layer(sprite, "child0"));

    wb_sprite_reset(sprite);
    TEST_ASSERT_NULL(wb_sprite_get_layer(sprite, "child0"));
    add_quad("body", NULL);
    render_mesh(6);
}

static void test_dino_survives_save_and_reload_exactly(void)
{
    load_dino();
    size_t length = wb_sprite_save(sprite, text, sizeof(text));
    TEST_ASSERT_TRUE(length > 0);
    TEST_ASSERT_EQUAL_size_t(strlen(text), length);
    wb_sprite_reset_animation_selection(sprite, "run");
    wb_sprite_set_time(sprite, 0.7f);
    float pose[210 * 3];
    memcpy(pose, wb_mesh_get_vertex_buffer(render_mesh(210)), sizeof(pose));

    TEST_ASSERT_TRUE(wb_sprite_load(sprite, text));
    TEST_ASSERT_EQUAL_size_t(length, wb_sprite_save(sprite, saved, sizeof(saved)));
    TEST_ASSERT_EQUAL_STRING(text, saved);
    wb_sprite_reset_animation_selection(sprite, "run");
    wb_sprite_set_time(sprite, 0.7f);
    TEST_ASSERT_EQUAL_MEMORY(pose, wb_mesh_get_vertex_buffer(render_mesh(210)), sizeof(pose));
}

// Try every size up to the spare room promised in the header. The document's scratch memory is
// based on the buffer size, so this also checks that it never runs out first.
static void test_save_needs_only_a_little_spare_room(void)
{
    add_moving_body();
    size_t length = wb_sprite_save(sprite, text, sizeof(text));
    TEST_ASSERT_TRUE(length > 0);
    const size_t enough = length + 1024;
    for (size_t size = 1; size <= enough; size++) {
        memset(saved, 'x', sizeof(saved));
        size_t result = wb_sprite_save(sprite, saved, size);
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
    wb_sprite_set_scale(sprite, NAN);
    TEST_ASSERT_EQUAL_size_t(0, wb_sprite_save(sprite, saved, sizeof(saved)));
    wb_sprite_set_scale(sprite, 1);
    wb_layer_set_name(wb_sprite_get_layer(sprite, "head"), "\xff");
    TEST_ASSERT_EQUAL_size_t(0, wb_sprite_save(sprite, saved, sizeof(saved)));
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
