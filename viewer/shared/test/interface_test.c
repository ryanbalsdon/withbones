#include "unity.h"
#include "../interface.h"
#include "../scene.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Run from the repository root. These use the viewer like a person would, by
// finding the buttons on screen from the pictures it draws.
static char json[1 << 17], ttf[1 << 17];
static const float WIDTH = 1000, HEIGHT = 860;

void setUp(void)
{
  TEST_ASSERT_TRUE(start_interface(json, ttf, "Test"));
  resize_interface(WIDTH, HEIGHT, 1);
}

void tearDown(void)
{
  stop_interface();
}

static int pictures_of(image_name_t image, picture_t* found)
{
  picture_t pictures[MAX_PICTURES];
  int count = build_pictures(pictures), matches = 0;
  for (int i = 0; i < count; i++)
    if (pictures[i].image == image)
    {
      *found = pictures[i];
      matches++;
    }
  return matches;
}

static bool is_dino_shown(void)
{
  picture_t p;
  return pictures_of(IMAGE_SKIN, &p) == 1;
}

static bool is_clock_shown(void)
{
  picture_t p;
  return pictures_of(IMAGE_CLOCK, &p) == 1;
}

// How far across the scene the dinosaur or clock reaches, to tell poses apart.
static float pose(void)
{
  picture_t picture;
  float sum = 0;
  TEST_ASSERT_TRUE(pictures_of(is_clock() ? IMAGE_CLOCK : IMAGE_SKIN, &picture));
  const wb_vertex_t* positions = wb_mesh_get_positions(picture.mesh);
  const wb_uv_t* uvs = wb_mesh_get_uvs(picture.mesh);
  int count = wb_mesh_vertex_count(picture.mesh);
  for (int i = 0; i < count; i++)
    sum += positions[i].x + 2 * positions[i].y + 1000 * uvs[i].u;
  return sum;
}

typedef enum { WALK, JUMP, RUN, CLOCK, EXPLODE, RAIN, PLAY, BUTTONS } button_t;

// Finds the buttons by moving over the window and watching for controls. They are
// in reading order, and the timeline comes last.
typedef struct {
  float left, right, top, bottom;
} box_t;
static int find_controls(float width, float height, box_t boxes[16])
{
  int count = 0;
  for (float y = 1; y < height; y += 2)
  {
    for (float x = 1; x < width; x += 2)
    {
      move_pointer(x, y);
      if (!is_pointer_on_control()) continue;
      int i = 0;
      while (i < count && !(x >= boxes[i].left - 3 && x <= boxes[i].right + 3 && y <= boxes[i].bottom + 3))
        i++;
      if (i == count)
      {
        TEST_ASSERT_TRUE(count < 16);
        boxes[count++] = (box_t){x, x, y, y};
      }
      boxes[i].right = fmaxf(boxes[i].right, x);
      boxes[i].bottom = y;
    }
  }
  forget_pointer();
  return count;
}

static box_t boxes[16];
static float middle_x(int i)
{
  return (boxes[i].left + boxes[i].right) / 2;
}

static float middle_y(int i)
{
  return (boxes[i].top + boxes[i].bottom) / 2;
}

static void click(int i)
{
  press_pointer(middle_x(i), middle_y(i));
  release_pointer(middle_x(i), middle_y(i));
}

static void test_shows_every_control_inside_the_window(void)
{
  const float sizes[][2] = {{1000, 860}, {1920, 1080}, {390, 760}, {760, 390}, {320, 568}};
  for (int s = 0; s < 5; s++)
  {
    resize_interface(sizes[s][0], sizes[s][1], 2);
    TEST_ASSERT_EQUAL_INT(BUTTONS + 1, find_controls(sizes[s][0], sizes[s][1], boxes));
    for (int i = 0; i < BUTTONS; i++)
    {
      TEST_ASSERT_FLOAT_WITHIN(3, 40, boxes[i].bottom - boxes[i].top);
      TEST_ASSERT_TRUE(boxes[i].right - boxes[i].left > 40);
      TEST_ASSERT_TRUE(boxes[i].left > 10 && boxes[i].right < sizes[s][0] - 10);
      TEST_ASSERT_TRUE(boxes[i].top > 10 && boxes[i].bottom < sizes[s][1] - 10);
    }
  }
}

static void test_buttons_choose_what_is_shown(void)
{
  find_controls(WIDTH, HEIGHT, boxes);
  TEST_ASSERT_TRUE(is_dino_shown());
  float walk = pose();
  click(JUMP);
  TEST_ASSERT_TRUE(is_dino_shown());
  TEST_ASSERT_TRUE(pose() != walk);
  click(CLOCK);
  TEST_ASSERT_TRUE(is_clock_shown());
  TEST_ASSERT_FALSE(is_dino_shown());
  TEST_ASSERT_TRUE(is_raining());
  click(RAIN);
  TEST_ASSERT_FALSE(is_raining());
  click(WALK);
  TEST_ASSERT_EQUAL_FLOAT(walk, pose());
}

static void test_explode_hides_the_subject_until_it_settles(void)
{
  find_controls(WIDTH, HEIGHT, boxes);
  click(EXPLODE);
  TEST_ASSERT_FALSE(is_dino_shown());
  for (int i = 0; i < 40; i++)
    advance_interface(0.1f);
  TEST_ASSERT_TRUE(is_dino_shown());
}

static void test_sliding_off_a_button_cancels_it(void)
{
  find_controls(WIDTH, HEIGHT, boxes);
  press_pointer(middle_x(CLOCK), middle_y(CLOCK));
  release_pointer(middle_x(CLOCK), 5);
  TEST_ASSERT_FALSE(is_clock());
  press_pointer(middle_x(CLOCK), middle_y(CLOCK));
  release_pointer(middle_x(RAIN), middle_y(RAIN));
  TEST_ASSERT_FALSE(is_clock() || is_raining());
  press_pointer(5, 5);
  release_pointer(middle_x(CLOCK), middle_y(CLOCK));
  TEST_ASSERT_FALSE(is_clock());
  press_pointer(middle_x(CLOCK), middle_y(CLOCK));
  forget_pointer();
  release_pointer(middle_x(CLOCK), middle_y(CLOCK));
  TEST_ASSERT_FALSE(is_clock());
}

static void test_dragging_the_timeline_moves_and_pauses(void)
{
  find_controls(WIDTH, HEIGHT, boxes);
  float start = pose();
  press_pointer(middle_x(BUTTONS), middle_y(BUTTONS));
  float halfway = pose();
  TEST_ASSERT_TRUE(halfway != start);
  // The drag carries on away from the track, and stops at its ends.
  move_pointer(-500, 5);
  TEST_ASSERT_EQUAL_FLOAT(start, pose());
  move_pointer(middle_x(BUTTONS), 5);
  TEST_ASSERT_EQUAL_FLOAT(halfway, pose());
  release_pointer(middle_x(BUTTONS), 5);
  move_pointer(-500, 5);
  advance_interface(0.1f);
  TEST_ASSERT_EQUAL_FLOAT(halfway, pose());
  click(PLAY);
  advance_interface(0.1f);
  TEST_ASSERT_TRUE(pose() != halfway);
}

static void test_clock_has_no_timeline(void)
{
  press_key('4');
  TEST_ASSERT_EQUAL_INT(BUTTONS, find_controls(WIDTH, HEIGHT, boxes));
}

static void test_keys_match_the_buttons(void)
{
  press_key('4');
  TEST_ASSERT_TRUE(is_clock() && is_raining());
  press_key('R');
  TEST_ASSERT_FALSE(is_raining());
  press_key(' ');
  float paused = pose();
  advance_interface(0.1f);
  TEST_ASSERT_EQUAL_FLOAT(paused, pose());
  press_key('>');
  TEST_ASSERT_TRUE(pose() != paused);
  press_key('X');
  TEST_ASSERT_TRUE(is_exploding());
}

static void test_text_is_baked_again_only_when_its_size_changes(void)
{
  int title = image_version(IMAGE_TITLE), clock = image_version(IMAGE_CLOCK);
  resize_interface(WIDTH, HEIGHT, 1);
  TEST_ASSERT_EQUAL_INT(title, image_version(IMAGE_TITLE));
  resize_interface(WIDTH, HEIGHT, 2);
  TEST_ASSERT_TRUE(image_version(IMAGE_TITLE) > title && image_version(IMAGE_CLOCK) > clock);
  TEST_ASSERT_TRUE(is_dino_shown());
}

static void test_survives_silly_sizes(void)
{
  const float sizes[] = {-1, 0, 0.5f, 1, 50, 20000};
  for (int i = 0; i < 36; i++)
  {
    resize_interface(sizes[i / 6], sizes[i % 6], i % 5);
    wb_rect_t view = visible_rect();
    TEST_ASSERT_TRUE(isfinite(view.size.width) && view.size.width > 0 && view.size.height > 0);
    for (image_name_t image = IMAGE_TITLE; image < IMAGE_COUNT; image++)
      TEST_ASSERT_NOT_NULL(image_pixels(image).pixels);
    is_dino_shown();
  }
}

static bool read_file(const char* path, char* buffer, size_t size)
{
  FILE* file = fopen(path, "rb");
  size_t length = file ? fread(buffer, 1, size - 1, file) : 0;
  if (file) fclose(file);
  return length > 0 && length < size - 1;
}

static void run_effects(float seconds)
{
  for (float time = 0; time < seconds; time += 0.02f)
    advance_effects(0, 0.02f);
}

// The clock hangs too high for drops to bounce up to it from the ground.
static void test_rain_bounces_off_the_clock(void)
{
  press_key('4');
  run_effects(3);
  float highest_splash = 0;
  for (int i = 0; i < wb_blaster_particle_count(scene_rain()); i++)
  {
    wb_particle_t drop = wb_blaster_particles(scene_rain())[i];
    if (drop.velocity.y > 0) highest_splash = fmaxf(highest_splash, drop.position.y);
  }
  TEST_ASSERT_TRUE(highest_splash > subject_lower_left().y);
}

static void test_explosion_leaves_out_invisible_parts_of_the_skin(void)
{
  const unsigned char clear[] = {255, 255, 255, 0};
  set_skin((wb_image_t){clear, 1, 1});
  explode(0);
  TEST_ASSERT_FALSE(is_exploding());
  set_skin((wb_image_t){0});
  explode(0);
  TEST_ASSERT_TRUE(is_exploding());
}

int main(void)
{
  if (!read_file("viewer/shared/assets/dino.json", json, sizeof(json)) ||
      !read_file("viewer/shared/assets/TitanOne-Regular.ttf", ttf, sizeof(ttf)))
  {
    fprintf(stderr, "Cannot read the viewer's assets\n");
    return 1;
  }
  UNITY_BEGIN();
  RUN_TEST(test_shows_every_control_inside_the_window);
  RUN_TEST(test_buttons_choose_what_is_shown);
  RUN_TEST(test_explode_hides_the_subject_until_it_settles);
  RUN_TEST(test_sliding_off_a_button_cancels_it);
  RUN_TEST(test_dragging_the_timeline_moves_and_pauses);
  RUN_TEST(test_clock_has_no_timeline);
  RUN_TEST(test_keys_match_the_buttons);
  RUN_TEST(test_text_is_baked_again_only_when_its_size_changes);
  RUN_TEST(test_survives_silly_sizes);
  RUN_TEST(test_rain_bounces_off_the_clock);
  RUN_TEST(test_explosion_leaves_out_invisible_parts_of_the_skin);
  return UNITY_END();
}
