#include "unity.h"
#include "animation.h"
#include "json.h"
#include "layer.h"
#include <withbones/edit.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// Building, playing, saving and loading whole sprites. The dinosaur is the real one.

static wb_sprite_t* sprite;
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

static wb_layer_t* add_quad(const char* name, const char* parent)
{
  wb_layer_t* layer = wb_sprite_add_layer(sprite, name, parent);
  TEST_ASSERT_NOT_NULL(layer);
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(layer, i, i % 2, i / 2);
  return layer;
}

static void add_translation(const char* layer, float time, float x)
{
  const wb_keyframe_t keyframe = {.type = WB_KEYFRAME_TYPE_TRANSLATION, .time = time, .x = x};
  TEST_ASSERT_TRUE(wb_sprite_add_keyframe(sprite, "move", layer, keyframe));
}

static void add_moving_body(void)
{
  add_quad("body", NULL);
  add_quad("head", "body");
  TEST_ASSERT_TRUE(wb_sprite_add_animation(sprite, "move", "body"));
  add_translation("body", 0, 0);
  add_translation("body", 2, 1);
}

static wb_mesh_t* render_mesh(int count)
{
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  TEST_ASSERT_NOT_NULL(mesh);
  TEST_ASSERT_EQUAL_INT(count, wb_mesh_vertex_count(mesh));
  return mesh;
}

static void test_layers_require_existing_parent_and_unique_name(void)
{
  add_quad("body", NULL);
  TEST_ASSERT_NULL(wb_sprite_add_layer(sprite, "head", "missing"));
  wb_layer_t* head = add_quad("head", "body");
  TEST_ASSERT_NULL(wb_sprite_add_layer(sprite, "head", NULL));
  TEST_ASSERT_EQUAL_PTR(head, wb_sprite_get_layer(sprite, "head"));
}

static void test_animation_requires_existing_layer_and_unique_track(void)
{
  add_moving_body();
  TEST_ASSERT_FALSE(wb_sprite_add_animation(sprite, "move", "missing"));
  TEST_ASSERT_FALSE(wb_sprite_add_animation(sprite, "move", "body"));
}

static void test_length_is_the_longest_of_every_layer(void)
{
  add_moving_body();
  wb_sprite_set_animation_length(sprite, "move", 4);
  TEST_ASSERT_TRUE(wb_sprite_add_animation(sprite, "move", "head")); // a new one is 2 seconds long
  TEST_ASSERT_EQUAL_FLOAT(4, wb_sprite_get_animation_length(sprite, "move"));
  // Files have one length for both.
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, saved, sizeof(saved)) > 0);
  const char* first = strstr(saved, "\"length\":4");
  TEST_ASSERT_NOT_NULL(first);
  TEST_ASSERT_NULL(strstr(first + 1, "\"length\""));
  wb_sprite_set_animation_length(sprite, "move", 3);
  TEST_ASSERT_EQUAL_FLOAT(3, wb_sprite_get_animation_length(sprite, "move"));
}

static void test_child_inherits_scaled_motion(void)
{
  add_moving_body();
  wb_sprite_set_scale(sprite, 2);
  wb_sprite_add_animation_selection(sprite, "move", 0.5f);
  wb_sprite_set_time(sprite, 0.5f);
  const float* vertices = wb_mesh_get_positions(render_mesh(12))->data;
  TEST_ASSERT_EQUAL_FLOAT(1, vertices[0]);
  TEST_ASSERT_EQUAL_FLOAT(1, vertices[18]);
  TEST_ASSERT_EQUAL_FLOAT(3, vertices[21]);
}

static void test_reload_orders_children_across_roots(void)
{
  add_moving_body();
  TEST_ASSERT_TRUE(wb_sprite_add_animation(sprite, "move", "head"));
  add_translation("head", 0, 0.25f);
  wb_sprite_set_scale(sprite, 2);
  add_quad("other", NULL);
  size_t length = wb_sprite_save(sprite, saved, sizeof(saved));
  TEST_ASSERT_TRUE(length > 0);
  yyjson_doc* parsed = yyjson_read(saved, length, 0);
  yyjson_mut_doc* doc = yyjson_doc_mut_copy(parsed, NULL);
  yyjson_mut_val* body = yyjson_mut_arr_get(yyjson_mut_obj_get(yyjson_mut_doc_get_root(doc), "layers"), 0);
  yyjson_mut_val* head = yyjson_mut_arr_get(yyjson_mut_obj_get(body, "children"), 0);
  TEST_ASSERT_TRUE(yyjson_mut_obj_add_int(doc, body, "z", 12));
  TEST_ASSERT_TRUE(yyjson_mut_obj_add_int(doc, head, "z", -14));
  TEST_ASSERT_TRUE(yyjson_mut_write_buf(saved, sizeof(saved), doc, 0, NULL) > 0);
  yyjson_mut_doc_free(doc);
  yyjson_doc_free(parsed);
  TEST_ASSERT_TRUE(wb_sprite_load(sprite, saved));
  wb_sprite_reset_animation_selection(sprite, "move");
  wb_sprite_set_time(sprite, 1);
  const float* vertices = wb_mesh_get_positions(render_mesh(18))->data;
  // The head adds its local translation to the body's before scaling.
  TEST_ASSERT_EQUAL_FLOAT_MESSAGE(1.5f, vertices[0], "head should draw first");
  TEST_ASSERT_EQUAL_FLOAT_MESSAGE(0, vertices[18], "other root should draw second");
  TEST_ASSERT_EQUAL_FLOAT_MESSAGE(1, vertices[36], "body should draw last");
}

static void test_invalid_reload_preserves_existing_layers(void)
{
  add_moving_body();
  const char* invalid[] = {
      "",
      "{",
      "[]",
      "{}",
      "{\"layers\": []}",
      "{\"image\": {\"size\": [1, 1]}}",
      "{\"image\": {\"size\": [1, 0]}, \"layers\": []}",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"z\": 1}]}",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": 1}]}",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"lost\", \"cut\": [0, 0, 1, 1], "
      "\"follows\": {\"upper left\": \"nobody\"}}]}",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"not a name\", \"cut\": [0, 0, 1, 1], "
      "\"follows\": {\"upper left\": 1}}]}",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"no place in the image\", \"shape\": [0, 0, "
      "1, 1]}]}",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"twin\", \"children\": [{\"name\": "
      "\"twin\"}]}]}",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"a layer name that is far too long\"}]}",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"a\"}], \"animations\": "
      "[{\"name\": \"an animation name that is too long\", \"length\": 1, \"layers\": {\"a\": []}}]}",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"a\"}], \"animations\": "
      "[{\"name\": \"twin\", \"length\": 1, \"layers\": {\"a\": []}}, "
      "{\"name\": \"twin\", \"length\": 1, \"layers\": {\"a\": []}}]}",
      "{\"image\": {\"size\": [1, 1]}, \"name\": \"a layer on its own\"}",
  };
  for (size_t i = 0; i < sizeof(invalid) / sizeof(*invalid); i++)
  {
    TEST_ASSERT_NULL_MESSAGE(wb_sprite_load(sprite, invalid[i]), invalid[i]);
    TEST_ASSERT_NOT_NULL(wb_sprite_get_layer(sprite, "head"));
  }
}

static void load_dino(void)
{
  FILE* input = fopen("src/sprite/test/dino.json", "rb");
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
  wb_sprite_reset_animation_selection(sprite, "walk");
  wb_mesh_t* mesh = render_mesh(186);
  float pose[186 * 3], uv[186 * 2];
  memcpy(pose, wb_mesh_get_positions(mesh), sizeof(pose));
  memcpy(uv, wb_mesh_get_uvs(mesh), sizeof(uv));
  wb_sprite_set_time(sprite, 0.5f);
  mesh = render_mesh(186);
  TEST_ASSERT_TRUE_MESSAGE(memcmp(pose, wb_mesh_get_positions(mesh), sizeof(pose)) != 0,
                           "Walk pose did not change after half a second");
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(uv, wb_mesh_get_uvs(mesh), 186 * 2);
}

static void test_layer_growth_keeps_every_layer_and_copies_names(void)
{
  wb_layer_set_z(add_quad("body", NULL), 7);
  add_quad("head", "body");
  char name[32];
  for (int i = 0; i < 20; i++)
  {
    snprintf(name, sizeof(name), "root%d", i);
    add_quad(name, NULL);
    snprintf(name, sizeof(name), "child%d", i);
    add_quad(name, "body");
  }
  TEST_ASSERT_EQUAL_INT(7, wb_layer_get_z(wb_sprite_get_layer(sprite, "body")));
  TEST_ASSERT_EQUAL_INT(0, wb_layer_get_parent(wb_sprite_get_layer(sprite, "head")));
  TEST_ASSERT_NOT_NULL(wb_sprite_get_layer(sprite, "root0"));
  TEST_ASSERT_NOT_NULL(wb_sprite_get_layer(sprite, "child0"));
}

static void test_dino_survives_save_and_reload_exactly(void)
{
  load_dino();
  size_t length = wb_sprite_save(sprite, text, sizeof(text));
  TEST_ASSERT_TRUE(length > 0);
  TEST_ASSERT_EQUAL_size_t(strlen(text), length);
  wb_sprite_reset_animation_selection(sprite, "run");
  wb_sprite_set_time(sprite, 0.7f);
  float pose[186 * 3];
  memcpy(pose, wb_mesh_get_positions(render_mesh(186)), sizeof(pose));

  TEST_ASSERT_TRUE(wb_sprite_load(sprite, text));
  TEST_ASSERT_EQUAL_size_t(length, wb_sprite_save(sprite, saved, sizeof(saved)));
  TEST_ASSERT_EQUAL_STRING(text, saved);
  wb_sprite_reset_animation_selection(sprite, "run");
  wb_sprite_set_time(sprite, 0.7f);
  TEST_ASSERT_EQUAL_MEMORY(pose, wb_mesh_get_positions(render_mesh(186)), sizeof(pose));
}

// Try every size up to the spare room promised in the header. The document's scratch memory is
// based on the buffer size, so this also checks that it never runs out first.
static void test_save_needs_only_a_little_spare_room(void)
{
  add_moving_body();
  size_t length = wb_sprite_save(sprite, text, sizeof(text));
  TEST_ASSERT_TRUE(length > 0);
  const size_t enough = length + 1024;
  for (size_t size = 1; size <= enough; size++)
  {
    memset(saved, 'x', sizeof(saved));
    size_t result = wb_sprite_save(sprite, saved, size);
    TEST_ASSERT_EQUAL_CHAR('x', saved[size]);
    if (size <= length || !result)
    {
      TEST_ASSERT_EQUAL_size_t(0, result);
      TEST_ASSERT_EQUAL_STRING("", saved);
    }
    else
    {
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
  TEST_ASSERT_EQUAL_STRING("", saved);
  wb_sprite_set_scale(sprite, 1);
  wb_layer_set_name(wb_sprite_get_layer(sprite, "head"), "\xff");
  TEST_ASSERT_EQUAL_size_t(0, wb_sprite_save(sprite, saved, sizeof(saved)));
}

static void test_empty_names_are_rejected(void)
{
  add_moving_body();
  TEST_ASSERT_NULL(wb_sprite_add_layer(sprite, NULL, NULL));
  TEST_ASSERT_NULL(wb_sprite_add_layer(sprite, "", NULL));
  TEST_ASSERT_FALSE(wb_sprite_add_animation(sprite, NULL, "body"));
  TEST_ASSERT_FALSE(wb_sprite_add_animation(sprite, "", "body"));
}

static void test_names_that_are_too_long_are_rejected(void)
{
  add_moving_body();
  const char* longest = "1234567890123456789012345678901";
  const char* too_long = "12345678901234567890123456789012";
  TEST_ASSERT_NULL(wb_sprite_add_layer(sprite, too_long, NULL));
  TEST_ASSERT_FALSE(wb_sprite_add_animation(sprite, too_long, "body"));
  render_mesh(12); // nothing was added
  TEST_ASSERT_NOT_NULL(wb_sprite_add_layer(sprite, longest, NULL));
  TEST_ASSERT_TRUE(wb_sprite_add_animation(sprite, longest, longest));
  TEST_ASSERT_NOT_NULL(wb_sprite_get_layer(sprite, longest));
}

static void test_animation_length_ignores_impossible_values(void)
{
  add_moving_body();
  const float impossible[] = {0, -1, NAN, INFINITY};
  wb_sprite_set_animation_length(sprite, "move", 0.5f);
  for (int i = 0; i < 4; i++)
    wb_sprite_set_animation_length(sprite, "move", impossible[i]);
  TEST_ASSERT_EQUAL_FLOAT(0.5f, wb_sprite_get_animation_length(sprite, "move"));
  TEST_ASSERT_EQUAL_FLOAT(0, wb_sprite_get_animation_length(sprite, "missing"));
}

static void test_loading_starts_from_the_beginning(void)
{
  add_moving_body();
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, saved, sizeof(saved)) > 0);
  wb_sprite_set_time(sprite, 1);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, saved));
  wb_sprite_reset_animation_selection(sprite, "move");
  TEST_ASSERT_EQUAL_FLOAT(0, wb_mesh_bounds(render_mesh(12)).origin.x);
}

// Files measure in pixels, but a sprite is the same size however many its image has.
static void test_the_size_of_the_image_only_changes_the_file(void)
{
  add_moving_body();
  wb_layer_set_layout(wb_sprite_get_layer(sprite, "head"),
                      (wb_layout_t){.pivot = {0.5f, 0.25f}, .position = {0.25f, 0.125f}, .rotation = 90});
  wb_sprite_set_image_size(sprite, wb_size(200, 100));
  wb_sprite_set_image_size(sprite, wb_size(0, 100)); // not a size
  float before[12 * 3];
  memcpy(before, wb_mesh_get_positions(render_mesh(12)), sizeof(before));
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, saved, sizeof(saved)) > 0);
  TEST_ASSERT_NOT_NULL(strstr(saved, "{\"image\":{\"size\":[200,100]},\"layers\":"));
  TEST_ASSERT_NOT_NULL(strstr(saved, "\"pivot\":[100,50],\"translation\":[50,-25],\"rotation\":90}"));
  // The shape is a square as wide as the image, which is only half as high.
  TEST_ASSERT_NOT_NULL(strstr(saved, "\"cut\":[0,0,200,100],\"shape\":[0,-100,200,100]"));
  TEST_ASSERT_NOT_NULL(strstr(saved, "{\"time\":2,\"translation\":[200,0]}"));

  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, saved));
  TEST_ASSERT_EQUAL_FLOAT(200, wb_sprite_get_image_size(sprite).width);
  TEST_ASSERT_EQUAL_FLOAT(100, wb_sprite_get_image_size(sprite).height);
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(before, wb_mesh_get_positions(render_mesh(12)), 12 * 3);
}

static void test_the_image_file_is_kept_for_whoever_loads_it(void)
{
  TEST_ASSERT_NULL(wb_sprite_get_image_file(sprite));
  TEST_ASSERT_TRUE(wb_sprite_set_image_file(sprite, "art/hero.png"));
  char too_long[WB_IMAGE_FILE_SIZE + 1] = "";
  memset(too_long, 'p', WB_IMAGE_FILE_SIZE);
  TEST_ASSERT_FALSE(wb_sprite_set_image_file(sprite, too_long));
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, saved, sizeof(saved)) > 0);
  TEST_ASSERT_EQUAL_STRING("{\"image\":{\"file\":\"art/hero.png\",\"size\":[1,1]},\"layers\":[]}", saved);
  TEST_ASSERT_TRUE(wb_sprite_set_image_file(sprite, NULL));
  TEST_ASSERT_NULL(wb_sprite_get_image_file(sprite));
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, saved));
  TEST_ASSERT_EQUAL_STRING("art/hero.png", wb_sprite_get_image_file(sprite));
}

static void test_the_frame_is_kept_for_whoever_draws_it(void)
{
  add_moving_body();
  TEST_ASSERT_EQUAL_FLOAT(0, wb_sprite_get_frame_size(sprite).width);
  TEST_ASSERT_EQUAL_FLOAT(0, wb_sprite_get_frame_size(sprite).height);
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, sizeof(text)) > 0);
  TEST_ASSERT_NULL(strstr(text, "\"frame\""));
  float before[12 * 3];
  memcpy(before, wb_mesh_get_positions(render_mesh(12)), sizeof(before));

  wb_sprite_set_image_size(sprite, wb_size(200, 100));
  TEST_ASSERT_TRUE(wb_sprite_set_frame_size(sprite, wb_size(640, 360.5f)));
  TEST_ASSERT_FALSE(wb_sprite_set_frame_size(sprite, wb_size(640, 0)));
  TEST_ASSERT_FALSE(wb_sprite_set_frame_size(sprite, wb_size(-1, 360)));
  TEST_ASSERT_FALSE(wb_sprite_set_frame_size(sprite, wb_size(INFINITY, 360)));
  TEST_ASSERT_EQUAL_FLOAT_ARRAY(before, wb_mesh_get_positions(render_mesh(12)), 12 * 3);
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, saved, sizeof(saved)) > 0);
  TEST_ASSERT_NOT_NULL(strstr(saved, "{\"image\":{\"size\":[200,100],\"frame\":[640,360.5]},"));

  TEST_ASSERT_TRUE(wb_sprite_set_frame_size(sprite, wb_size(0, 0)));
  TEST_ASSERT_EQUAL_FLOAT(0, wb_sprite_get_frame_size(sprite).width);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, saved));
  TEST_ASSERT_EQUAL_FLOAT(640, wb_sprite_get_frame_size(sprite).width);
  TEST_ASSERT_EQUAL_FLOAT(360.5f, wb_sprite_get_frame_size(sprite).height);
  // One without a frame does not keep the last one's.
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  TEST_ASSERT_EQUAL_FLOAT(0, wb_sprite_get_frame_size(sprite).width);
}

static void test_a_scale_is_only_saved_if_it_changes_something(void)
{
  add_moving_body();
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, saved, sizeof(saved)) > 0);
  TEST_ASSERT_NULL(strstr(saved, "\"scale\""));
  wb_sprite_set_scale(sprite, 2.5f);
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, text, sizeof(text)) > 0);
  TEST_ASSERT_NOT_NULL(strstr(text, "\"scale\":2.5"));
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, saved));
  TEST_ASSERT_EQUAL_FLOAT(1, wb_sprite_get_scale(sprite));
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  TEST_ASSERT_EQUAL_FLOAT(2.5f, wb_sprite_get_scale(sprite));
}

static void test_save_needs_somewhere_to_write(void)
{
  add_moving_body();
  saved[0] = 'x';
  TEST_ASSERT_EQUAL_size_t(0, wb_sprite_save(sprite, NULL, sizeof(saved)));
  TEST_ASSERT_EQUAL_size_t(0, wb_sprite_save(sprite, saved, 0));
  TEST_ASSERT_EQUAL_CHAR('x', saved[0]);
  TEST_ASSERT_EQUAL_size_t(0, wb_sprite_save(NULL, saved, sizeof(saved)));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_layers_require_existing_parent_and_unique_name);
  RUN_TEST(test_animation_requires_existing_layer_and_unique_track);
  RUN_TEST(test_length_is_the_longest_of_every_layer);
  RUN_TEST(test_child_inherits_scaled_motion);
  RUN_TEST(test_reload_orders_children_across_roots);
  RUN_TEST(test_invalid_reload_preserves_existing_layers);
  RUN_TEST(test_dino_walk_changes_positions_and_preserves_uvs);
  RUN_TEST(test_dino_survives_save_and_reload_exactly);
  RUN_TEST(test_save_needs_only_a_little_spare_room);
  RUN_TEST(test_save_rejects_values_json_cannot_hold);
  RUN_TEST(test_layer_growth_keeps_every_layer_and_copies_names);
  RUN_TEST(test_empty_names_are_rejected);
  RUN_TEST(test_names_that_are_too_long_are_rejected);
  RUN_TEST(test_animation_length_ignores_impossible_values);
  RUN_TEST(test_loading_starts_from_the_beginning);
  RUN_TEST(test_the_size_of_the_image_only_changes_the_file);
  RUN_TEST(test_the_image_file_is_kept_for_whoever_loads_it);
  RUN_TEST(test_the_frame_is_kept_for_whoever_draws_it);
  RUN_TEST(test_a_scale_is_only_saved_if_it_changes_something);
  RUN_TEST(test_save_needs_somewhere_to_write);
  return UNITY_END();
}
