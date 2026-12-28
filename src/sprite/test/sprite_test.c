#include "unity.h"
#include "animation.h"
#include "json.h"
#include "layer.h"
#include <withbones/sprite.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// Building, playing, saving and loading whole sprites. The dinosaur is the real one from the demo.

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
  TEST_ASSERT_TRUE(wb_sprite_load(
      sprite, "{\"scale\": 1, \"layers\": [{\"name\": \"body\", \"animations\": [{\"name\": \"move\", "
              "\"length\": 2}], \"children\": [{\"name\": \"head\", \"animations\": [{\"name\": \"move\", "
              "\"length\": 4}]}]}]}"));
  TEST_ASSERT_EQUAL_FLOAT(4, wb_sprite_get_animation_length(sprite, "move"));
  wb_sprite_set_animation_length(sprite, "move", 3);
  TEST_ASSERT_EQUAL_FLOAT(3, wb_sprite_get_animation_length(sprite, "move"));
  TEST_ASSERT_TRUE(wb_sprite_save(sprite, saved, sizeof(saved)) > 0);
  const char* first = strstr(saved, "\"length\":3");
  TEST_ASSERT_NOT_NULL(first);
  TEST_ASSERT_NOT_NULL(strstr(first + 1, "\"length\":3"));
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
  TEST_ASSERT_TRUE(yyjson_mut_set_int(yyjson_mut_obj_get(body, "render_order"), 12));
  TEST_ASSERT_TRUE(yyjson_mut_set_int(yyjson_mut_obj_get(head, "render_order"), -2));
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
      "{layers=[{name='old format'; animation_controller={};};];};",
      "{\"scale\": 1}",
      "{\"scale\": 1, \"layers\": [{\"render_order\": 1}]}",
      "{\"scale\": 1, \"layers\": [{\"name\": 1}]}",
      "{\"scale\": 1, \"layers\": [{\"name\": \"old format\", \"animation_controller\": {\"animations\": "
      "[]}}]}",
      "{\"scale\": 1, \"layers\": [{\"name\": \"lost\", "
      "\"vertices\": [{\"u\": 0, \"v\": 0, \"follows\": \"nobody\"}]}]}",
      "{\"scale\": 1, \"layers\": [{\"name\": \"not a name\", "
      "\"vertices\": [{\"u\": 0, \"v\": 0, \"follows\": 1}]}]}",
      "{\"scale\": 1, \"layers\": [{\"name\": \"no place in the image\", "
      "\"vertices\": [{\"x\": 1, \"y\": 1}]}]}",
      "{\"scale\": 1, \"layers\": [{\"name\": \"twin\", "
      "\"children\": [{\"name\": \"twin\"}]}]}",
      "{\"scale\": 1, \"layers\": [{\"name\": \"a layer name that is far too long\", "
      "\"render_order\": 1}]}",
      "{\"scale\": 1, \"layers\": [{\"name\": \"layer\", \"animations\": "
      "[{\"name\": \"an animation name that is too long\"}]}]}",
      "{\"scale\": 1, \"layers\": [{\"name\": \"layer\", \"animations\": "
      "[{\"name\": \"twin\"}, {\"name\": \"twin\"}]}]}",
      "{\"layers\": [{\"name\": \"no scale\"}]}",
      "{\"scale\": 1, \"name\": \"a layer on its own\"}",
  };
  for (size_t i = 0; i < sizeof(invalid) / sizeof(*invalid); i++)
  {
    TEST_ASSERT_NULL_MESSAGE(wb_sprite_load(sprite, invalid[i]), invalid[i]);
    TEST_ASSERT_NOT_NULL(wb_sprite_get_layer(sprite, "head"));
  }
}

static void load_dino(void)
{
  FILE* input = fopen("viewer/assets/dino.json", "rb");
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
  wb_layer_set_render_order(add_quad("body", NULL), 7);
  add_quad("head", "body");
  char name[32];
  for (int i = 0; i < 20; i++)
  {
    snprintf(name, sizeof(name), "root%d", i);
    add_quad(name, NULL);
    snprintf(name, sizeof(name), "child%d", i);
    add_quad(name, "body");
  }
  TEST_ASSERT_EQUAL_INT(7, wb_layer_get_render_order(wb_sprite_get_layer(sprite, "body")));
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
  RUN_TEST(test_save_needs_somewhere_to_write);
  return UNITY_END();
}
