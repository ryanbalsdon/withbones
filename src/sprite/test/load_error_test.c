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
  snprintf(text, sizeof(text), "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"hand\", %s}]}",
           details);
  snprintf(message, sizeof(message), "layer \"hand\": %s", expected);
  assert_error(message, text);
}

// These are the keys of an animation called "wave", in a sprite with one layer called "hand".
static bool load_animation(const char* details)
{
  char text[1024];
  snprintf(text, sizeof(text),
           "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"hand\"}], \"animations\": [{\"name\": "
           "\"wave\", %s}]}",
           details);
  return wb_sprite_load(sprite, text) != NULL;
}

static void assert_animation_error(const char* expected, const char* details)
{
  char message[300];
  snprintf(message, sizeof(message), "animation \"wave\": %s", expected);
  TEST_ASSERT_FALSE_MESSAGE(load_animation(details), details);
  TEST_ASSERT_EQUAL_STRING(message, wb_sprite_get_load_error(sprite));
}

static void assert_keyframe_error(const char* expected, const char* keyframes)
{
  char details[512], message[300];
  snprintf(details, sizeof(details), "\"length\": 1, \"layers\": {\"hand\": [%s]}", keyframes);
  snprintf(message, sizeof(message), "layer \"hand\": %s", expected);
  assert_animation_error(message, details);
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
  assert_error("\"image\" is missing", "{\"layers\": []}");
  assert_error("\"layers\" is missing", "{\"image\": {\"size\": [1, 1]}}");
  assert_error("layers[1]: \"name\" is missing",
               "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"arm\"}, {}]}");
  assert_layer_error("children[0]: \"name\" is missing", "\"children\": [{}]");
  assert_animation_error("\"length\" is missing", "\"layers\": {}");
  assert_animation_error("\"layers\" is missing", "\"length\": 1");
  assert_animation_error("its \"layers\" has none in it", "\"length\": 1, \"layers\": {}");
  assert_keyframe_error("keyframes[1]: \"time\" is missing",
                        "{\"time\": 0, \"rotation\": 1}, {\"rotation\": 1}");
  assert_keyframe_error(
      "keyframes[0]: it needs a \"translation\", \"rotation\", \"pivot\", \"scale\", \"alpha\" or \"z\"",
      "{\"time\": 0}");
}

static void test_unknown_keys_list_the_ones_that_belong(void)
{
  assert_layer_error("\"rotatoin\" does not belong here. These do: name, z, hidden, cut, shape, "
                     "follows, halfway, pivot, translation, rotation, alpha, children",
                     "\"rotatoin\": 5");
  assert_layer_error("follows: \"top left\" does not belong here. These do: lower left, lower right, upper "
                     "left, upper right",
                     "\"cut\": [0, 0, 1, 1], \"follows\": {\"top left\": \"hand\"}");
  assert_animation_error("\"doLoop\" does not belong here. These do: name, length, looping, layers",
                         "\"doLoop\": true");
}

static void test_values_of_the_wrong_kind_say_what_was_expected(void)
{
  assert_error("this should be an object, not this list", "[]");
  assert_error("\"scale\" should be a number, not text",
               "{\"image\": {\"size\": [1, 1]}, \"scale\": \"1\", \"layers\": []}");
  assert_error("\"scale\" should be a number, not one this large",
               "{\"image\": {\"size\": [1, 1]}, \"scale\": 1e300, \"layers\": []}");
  assert_error("\"image\" should be an object, not this list", "{\"image\": [1, 1], \"layers\": []}");
  assert_error("layers[0]: \"name\" should be text, not a number",
               "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": 1}]}");
  assert_layer_error("\"z\" should be a whole number, not a fraction", "\"z\": 1.5");
  assert_keyframe_error("keyframes[0]: \"z\" should be a whole number, not a fraction",
                        "{\"time\": 0, \"z\": 0.5}");
  assert_layer_error("\"hidden\" should be true or false, not a number", "\"hidden\": 1");
  assert_layer_error("\"children\" should be a list, not null", "\"children\": null");
  assert_layer_error("\"pivot\" should be a list of 2 numbers, not an object", "\"pivot\": {\"x\": 1}");
  assert_layer_error("\"pivot\" should be a list of 2 numbers, not this list", "\"pivot\": [1]");
  assert_layer_error("\"pivot\" should be a list of 2 numbers, not this list", "\"pivot\": [1, true]");
  assert_layer_error("\"alpha\" should be from 0 to 1", "\"alpha\": 50");
  assert_keyframe_error("keyframes[0]: \"alpha\" should be from 0 to 1", "{\"time\": 0, \"alpha\": -0.5}");
  assert_keyframe_error("keyframes[0]: \"easing\" should be \"ease_in_out_sine\", \"ease_in_sine\", "
                        "\"ease_out_sine\", \"linear\" or \"hold\"",
                        "{\"time\": 0, \"alpha\": 1, \"easing\": \"ease_in\"}");
  assert_animation_error("its \"length\" should be above 0", "\"length\": 0, \"layers\": {}");
  assert_animation_error("\"layers\" should be an object, not this list", "\"length\": 1, \"layers\": []");
  assert_animation_error("layer \"hand\": its keyframes should be a list, not an object",
                         "\"length\": 1, \"layers\": {\"hand\": {}}");
}

static void test_a_cut_is_a_box_or_four_corners(void)
{
  const char* problem =
      "should be 4 numbers, for its left, top, right and bottom, or 4 corners such as [10, 20]";
  const char* wrong[] = {"[]", "[1, 2, 3]", "[[0, 0], [1, 0], [0, 1]]", "[[0, 0], [1, 0], [0, 1], [1]]",
                         "[1, 2, 3, \"4\"]"};
  for (int i = 0; i < 5; i++)
  {
    char expected[200], details[200];
    snprintf(expected, sizeof(expected), "\"cut\" %s", problem);
    snprintf(details, sizeof(details), "\"cut\": %s", wrong[i]);
    assert_layer_error(expected, details);
    snprintf(expected, sizeof(expected), "\"shape\" %s", problem);
    snprintf(details, sizeof(details), "\"cut\": [0, 0, 1, 1], \"shape\": %s", wrong[i]);
    assert_layer_error(expected, details);
  }
  assert_layer_error("it has a \"shape\" but no \"cut\"", "\"shape\": [0, 0, 1, 1]");
  assert_layer_error("it has a \"follows\" but no \"cut\"", "\"follows\": {\"upper left\": \"hand\"}");
  TEST_ASSERT_NOT_NULL(
      wb_sprite_load(sprite, "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"bone\"}]}"));
}

static void test_corners_can_only_follow_real_layers(void)
{
  assert_layer_error("follows: \"upper left\" is \"arn\", but no layer has that name",
                     "\"cut\": [0, 0, 1, 1], \"follows\": {\"upper left\": \"arn\"}");
  assert_layer_error("halfway: \"lower right\" is \"arn\", but no layer has that name",
                     "\"cut\": [0, 0, 1, 1], \"halfway\": {\"lower right\": \"arn\"}");
  assert_layer_error("\"upper left\" is in both \"follows\" and \"halfway\"",
                     "\"cut\": [0, 0, 1, 1], \"follows\": {\"upper left\": \"hand\"}, "
                     "\"halfway\": {\"upper left\": \"hand\"}");
}

static void test_names_have_to_be_usable(void)
{
  assert_error("layers[0]: its name is empty",
               "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"\"}]}");
  assert_error(
      "layer \"a name that is longer than it can be\": its name is 36 bytes long, but the most is 31",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"a name that is longer than it can be\"}]}");
  assert_layer_error("another layer has the same name", "\"children\": [{\"name\": \"hand\"}]");
  assert_animation_error("another animation has the same name",
                         "\"length\": 1, \"layers\": {\"hand\": []}}, "
                         "{\"name\": \"wave\", \"length\": 1, \"layers\": {\"hand\": []}");
}

static void test_an_image_needs_a_size_and_can_have_a_file(void)
{
  assert_error("image: \"size\" is missing", "{\"image\": {\"file\": \"a.png\"}, \"layers\": []}");
  assert_error("image: its \"size\" should be a width and height above 0",
               "{\"image\": {\"size\": [0, 1]}, \"layers\": []}");
  assert_error("image: its \"file\" is empty",
               "{\"image\": {\"file\": \"\", \"size\": [1, 1]}, \"layers\": []}");
  assert_error("image: its \"frame\" should be a width and height above 0",
               "{\"image\": {\"size\": [1, 1], \"frame\": [640, 0]}, \"layers\": []}");
  assert_error("image: \"frame\" should be a list of 2 numbers, not a number",
               "{\"image\": {\"size\": [1, 1], \"frame\": 640}, \"layers\": []}");
  char path[WB_IMAGE_FILE_SIZE + 1], text[400];
  memset(path, 'p', sizeof(path) - 1);
  path[sizeof(path) - 1] = '\0';
  snprintf(text, sizeof(text), "{\"image\": {\"file\": \"%s\", \"size\": [1, 1]}, \"layers\": []}", path);
  assert_error("image: its \"file\" is 256 bytes long, but the most is 255", text);
  path[sizeof(path) - 2] = '\0';
  snprintf(text, sizeof(text), "{\"image\": {\"file\": \"%s\", \"size\": [1, 1]}, \"layers\": []}", path);
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, text));
  TEST_ASSERT_EQUAL_STRING(path, wb_sprite_get_image_file(sprite));
}

static void test_animations_can_only_move_real_layers(void)
{
  assert_animation_error("it moves \"hnad\", but no layer has that name",
                         "\"length\": 1, \"layers\": {\"hnad\": []}");
  assert_animation_error("layer \"hand\" is in it twice",
                         "\"length\": 1, \"layers\": {\"hand\": [], \"hand\": []}");
}

static void test_mistakes_in_keyframes_give_their_place(void)
{
  assert_keyframe_error("keyframes[1]: \"time\" should be a number, not text",
                        "{\"time\": 0, \"rotation\": 1}, {\"time\": \"1\"}");
  assert_keyframe_error("keyframes[0]: \"scale\" should be a list of 2 numbers, not a number",
                        "{\"time\": 0, \"scale\": 1}");
  assert_keyframe_error(
      "keyframes[1]: another keyframe has a \"rotation\" at the same time",
      "{\"time\": 0.5, \"rotation\": 1}, {\"time\": 0.5, \"rotation\": 2, \"scale\": [1, 1]}");
  // Different movements can ease differently at the same time.
  TEST_ASSERT_TRUE(load_animation("\"length\": 1, \"layers\": {\"hand\": [{\"time\": 0, \"rotation\": 1}, "
                                  "{\"time\": 0, \"scale\": [0, 0], \"easing\": \"linear\"}]}"));
}

// The path through its parents would be long, and layer names are never used twice.
static void test_a_nested_layer_is_found_by_its_own_name(void)
{
  assert_error(
      "layer \"finger\": \"pivot\" should be a list of 2 numbers, not a number",
      "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"arm\", \"children\": [{\"name\": \"hand\", "
      "\"children\": [{\"name\": \"finger\", \"pivot\": 1}]}]}]}");
}

static void test_a_long_key_is_cut_short(void)
{
  char key[2000], text[2100];
  memset(key, 'k', sizeof(key) - 1);
  key[sizeof(key) - 1] = '\0';
  snprintf(text, sizeof(text), "{\"%s\": 1}", key);
  TEST_ASSERT_NULL(wb_sprite_load(sprite, text));
  TEST_ASSERT_NOT_NULL(strstr(wb_sprite_get_load_error(sprite),
                              "does not belong here. These do: image, scale, layers, animations"));
}

static void test_a_load_that_works_clears_the_error(void)
{
  const char* works = "{\"image\": {\"size\": [1, 1]}, \"layers\": [{\"name\": \"body\"}]}";
  TEST_ASSERT_EQUAL_STRING("", wb_sprite_get_load_error(sprite));
  TEST_ASSERT_NULL(wb_sprite_load(sprite, "{}"));
  TEST_ASSERT_NOT_NULL(wb_sprite_load(sprite, works));
  TEST_ASSERT_EQUAL_STRING("", wb_sprite_get_load_error(sprite));
  // A failed load keeps the sprite, but says why.
  TEST_ASSERT_NULL(wb_sprite_load(sprite, "{}"));
  TEST_ASSERT_EQUAL_INT(1, wb_sprite_layer_count(sprite));
  TEST_ASSERT_EQUAL_STRING("\"image\" is missing", wb_sprite_get_load_error(sprite));
}

static void test_missing_values_have_defaults(void)
{
  TEST_ASSERT_TRUE(load_animation("\"length\": 1, \"layers\": {\"hand\": []}"));
  const wb_layer_t* hand = wb_sprite_layer_at(sprite, 0);
  TEST_ASSERT_EQUAL_FLOAT(1, wb_sprite_get_scale(sprite));
  TEST_ASSERT_EQUAL_INT(0, wb_layer_get_z(hand));
  TEST_ASSERT_FALSE(wb_layer_is_hidden(hand));
  TEST_ASSERT_FALSE(wb_layer_has_picture(hand));
  TEST_ASSERT_FALSE(wb_sprite_is_animation_looping(sprite, "wave"));
  TEST_ASSERT_TRUE(load_animation("\"length\": 1, \"looping\": true, \"layers\": {\"hand\": []}"));
  TEST_ASSERT_TRUE(wb_sprite_is_animation_looping(sprite, "wave"));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_mistakes_in_the_json_give_the_line_and_column);
  RUN_TEST(test_missing_things_are_named);
  RUN_TEST(test_unknown_keys_list_the_ones_that_belong);
  RUN_TEST(test_values_of_the_wrong_kind_say_what_was_expected);
  RUN_TEST(test_a_cut_is_a_box_or_four_corners);
  RUN_TEST(test_corners_can_only_follow_real_layers);
  RUN_TEST(test_names_have_to_be_usable);
  RUN_TEST(test_an_image_needs_a_size_and_can_have_a_file);
  RUN_TEST(test_animations_can_only_move_real_layers);
  RUN_TEST(test_mistakes_in_keyframes_give_their_place);
  RUN_TEST(test_a_nested_layer_is_found_by_its_own_name);
  RUN_TEST(test_a_long_key_is_cut_short);
  RUN_TEST(test_a_load_that_works_clears_the_error);
  RUN_TEST(test_missing_values_have_defaults);
  return UNITY_END();
}
