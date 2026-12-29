#include "unity.h"
#include <withbones/edit.h>
#include <stdio.h>
#include <string.h>

// What wb_sprite_get_load_error says about each kind of mistake.

static wb_sprite_t* sprite;

void setUp(void)
{
  sprite = wb_sprite_alloc();
  TEST_ASSERT_NOT_NULL(sprite);
}

void tearDown(void)
{
  sprite = wb_sprite_free(sprite);
}

static void assert_error(const char* expected, const char* text)
{
  TEST_ASSERT_NULL_MESSAGE(wb_sprite_load(sprite, text), text);
  TEST_ASSERT_EQUAL_STRING(expected, wb_sprite_get_load_error(sprite));
}

// Puts this after the name of a layer called "hand".
static void assert_layer_error(const char* expected, const char* details)
{
  char text[1024], message[300];
  snprintf(text, sizeof(text), "{\"scale\": 1, \"layers\": [{\"name\": \"hand\", %s}]}", details);
  snprintf(message, sizeof(message), "layer \"hand\": %s", expected);
  assert_error(message, text);
}

static void test_mistakes_in_the_json_give_the_line_and_column(void)
{
  assert_error("line 3, column 14: unexpected character, expected a JSON value",
               "{\n  \"scale\": 1,\n  \"layers\": [,]\n}");
  TEST_ASSERT_NULL(wb_sprite_load(sprite, "{\"scale\": 1,\n"));
  TEST_ASSERT_EQUAL_STRING_LEN("line 2, column 1: ", wb_sprite_get_load_error(sprite), 18);
  TEST_ASSERT_NULL(wb_sprite_load(sprite, ""));
  TEST_ASSERT_EQUAL_STRING_LEN("line 1, column 1: ", wb_sprite_get_load_error(sprite), 18);
  assert_error("there is no text", NULL);
}

static void test_missing_things_are_named(void)
{
  assert_error("\"scale\" is missing", "{\"layers\": []}");
  assert_error("\"layers\" is missing", "{\"scale\": 1}");
  assert_error("layers[1]: \"name\" is missing", "{\"scale\": 1, \"layers\": [{\"name\": \"arm\"}, {}]}");
  assert_layer_error("children[0]: \"name\" is missing", "\"children\": [{}]");
  assert_layer_error("vertices[1]: \"u\" is missing",
                     "\"vertices\": [{\"u\": 0, \"v\": 0}, {\"x\": 1, \"v\": 0}, {}, {}]");
}

static void test_unknown_keys_list_the_ones_that_belong(void)
{
  assert_layer_error("layout: \"rotatoin\" does not belong here. These do: pivot, position, rotation",
                     "\"layout\": {\"rotatoin\": 5}");
  assert_layer_error("\"animation_controller\" does not belong here. These do: name, hidden, render_order, "
                     "vertices, layout, animations, children",
                     "\"animation_controller\": {}");
}

static void test_values_of_the_wrong_kind_say_what_was_expected(void)
{
  assert_error("this should be an object, not a list", "[]");
  assert_error("\"scale\" should be a number, not text", "{\"scale\": \"1\", \"layers\": []}");
  assert_error("\"scale\" should be a number, not one this large", "{\"scale\": 1e300, \"layers\": []}");
  assert_error("layers[0]: \"name\" should be text, not a number",
               "{\"scale\": 1, \"layers\": [{\"name\": 1}]}");
  assert_layer_error("\"render_order\" should be a whole number, not a fraction", "\"render_order\": 1.5");
  assert_layer_error("\"hidden\" should be 0 or 1, not text", "\"hidden\": \"yes\"");
  assert_layer_error("\"children\" should be a list, not null", "\"children\": null");
  assert_layer_error("layout: pivot: \"x\" should be a number, not true or false",
                     "\"layout\": {\"pivot\": {\"x\": true}}");
}

static void test_layers_need_four_corners_or_none(void)
{
  assert_layer_error("\"vertices\" has 1 in it, but a layer has 4 corners", "\"vertices\": [{}]");
  assert_layer_error("\"vertices\" has 5 in it, but a layer has 4 corners",
                     "\"vertices\": [{}, {}, {}, {}, {}]");
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, "{\"scale\": 1, \"layers\": [{\"name\": \"bone\"}]}"));
}

static void test_corners_can_only_follow_real_layers(void)
{
  const char* corner = "{\"u\": 0, \"v\": 0}";
  char details[256];
  snprintf(details, sizeof(details), "\"vertices\": [%s, %s, %s, {\"u\": 0, \"v\": 0, \"follows\": \"arn\"}]",
           corner, corner, corner);
  assert_layer_error("vertices[3]: it follows \"arn\", but no layer has that name", details);
}

static void test_names_have_to_be_usable(void)
{
  assert_error("layers[0]: its name is empty", "{\"scale\": 1, \"layers\": [{\"name\": \"\"}]}");
  assert_error(
      "layer \"a name that is longer than it can be\": its name is 36 bytes long, but the most is 31",
      "{\"scale\": 1, \"layers\": [{\"name\": \"a name that is longer than it can be\"}]}");
  assert_layer_error("another layer has the same name", "\"children\": [{\"name\": \"hand\"}]");
  assert_layer_error("animation \"wave\": this layer has another animation with the same name",
                     "\"animations\": [{\"name\": \"wave\"}, {\"name\": \"wave\"}]");
}

static void test_mistakes_in_keyframes_give_their_place(void)
{
  assert_layer_error("animation \"wave\": keyframes[1]: \"time\" should be a number, not text",
                     "\"animations\": [{\"name\": \"wave\", \"keyframes\": [{}, {\"time\": \"1\"}]}]");
  assert_layer_error(
      "animation \"wave\": keyframes[0]: \"type\" is 4, but it can only be 0 to move, 1 to rotate, "
      "2 to move the pivot or 3 to scale",
      "\"animations\": [{\"name\": \"wave\", \"keyframes\": [{\"type\": 4}]}]");
}

static void test_a_scale_needs_both_of_its_numbers(void)
{
  assert_layer_error("animation \"wave\": keyframes[0]: a scale needs a \"y\"",
                     "\"animations\": [{\"name\": \"wave\", \"keyframes\": [{\"type\": 3, \"x\": 1}]}]");
  assert_layer_error("animation \"wave\": keyframes[0]: a scale needs an \"x\"",
                     "\"animations\": [{\"name\": \"wave\", \"keyframes\": [{\"type\": 3, \"y\": 1}]}]");
  // Nothing is a scale too, if it is meant.
  TEST_ASSERT_NOT_NULL(
      wb_sprite_load(sprite, "{\"scale\": 1, \"layers\": [{\"name\": \"a\", \"animations\": ["
                             "{\"name\": \"wave\", \"keyframes\": [{\"type\": 3, \"x\": 0, \"y\": 0}]}]}]}"));
}

// The path through its parents would be long, and layer names are never used twice.
static void test_a_nested_layer_is_found_by_its_own_name(void)
{
  assert_error("layer \"finger\": \"colour\" does not belong here. These do: name, hidden, render_order, "
               "vertices, layout, animations, children",
               "{\"scale\": 1, \"layers\": [{\"name\": \"arm\", \"children\": [{\"name\": \"hand\", "
               "\"children\": [{\"name\": \"finger\", \"colour\": 1}]}]}]}");
}

static void test_a_long_key_is_cut_short(void)
{
  char key[2000], text[2100];
  memset(key, 'k', sizeof(key) - 1);
  key[sizeof(key) - 1] = '\0';
  snprintf(text, sizeof(text), "{\"%s\": 1}", key);
  TEST_ASSERT_NULL(wb_sprite_load(sprite, text));
  TEST_ASSERT_NOT_NULL(
      strstr(wb_sprite_get_load_error(sprite), "does not belong here. These do: scale, layers"));
}

static void test_a_load_that_works_clears_the_error(void)
{
  const char* works = "{\"scale\": 1, \"layers\": [{\"name\": \"body\"}]}";
  TEST_ASSERT_EQUAL_STRING("", wb_sprite_get_load_error(sprite));
  TEST_ASSERT_NULL(wb_sprite_load(sprite, "{}"));
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, works));
  TEST_ASSERT_EQUAL_STRING("", wb_sprite_get_load_error(sprite));
  // A failed load keeps the sprite, but says why.
  TEST_ASSERT_NULL(wb_sprite_load(sprite, "{}"));
  TEST_ASSERT_EQUAL_INT(1, wb_sprite_layer_count(sprite));
  TEST_ASSERT_EQUAL_STRING("\"scale\" is missing", wb_sprite_get_load_error(sprite));
}

// They are written as 0 and 1, but people and programs often use true and false.
static void test_yes_or_no_can_be_true_or_false(void)
{
  TEST_ASSERT_NOT_NULL(wb_sprite_load(
      sprite, "{\"scale\": 1, \"layers\": [{\"name\": \"a\", \"hidden\": true, \"render_order\": 2.0, "
              "\"animations\": [{\"name\": \"loops\", \"doLoop\": true}, {\"name\": \"ends\", \"doLoop\": "
              "false}]}]}"));
  TEST_ASSERT_TRUE(wb_layer_is_hidden(wb_sprite_layer_at(sprite, 0)));
  TEST_ASSERT_EQUAL_INT(2, wb_layer_get_render_order(wb_sprite_layer_at(sprite, 0)));
  TEST_ASSERT_TRUE(wb_sprite_is_animation_looping(sprite, "loops"));
  TEST_ASSERT_FALSE(wb_sprite_is_animation_looping(sprite, "ends"));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_mistakes_in_the_json_give_the_line_and_column);
  RUN_TEST(test_missing_things_are_named);
  RUN_TEST(test_unknown_keys_list_the_ones_that_belong);
  RUN_TEST(test_values_of_the_wrong_kind_say_what_was_expected);
  RUN_TEST(test_layers_need_four_corners_or_none);
  RUN_TEST(test_corners_can_only_follow_real_layers);
  RUN_TEST(test_names_have_to_be_usable);
  RUN_TEST(test_mistakes_in_keyframes_give_their_place);
  RUN_TEST(test_a_scale_needs_both_of_its_numbers);
  RUN_TEST(test_a_nested_layer_is_found_by_its_own_name);
  RUN_TEST(test_a_long_key_is_cut_short);
  RUN_TEST(test_a_load_that_works_clears_the_error);
  RUN_TEST(test_yes_or_no_can_be_true_or_false);
  return UNITY_END();
}
