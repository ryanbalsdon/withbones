#include "unity.h"
#include "../interface.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Run from the repository root. These use the viewer like a person would, by
// finding the buttons on screen from the pictures it draws.
static char json[1 << 17], ttf[1 << 17];
static const float WIDTH = 1000, HEIGHT = 860;

void setUp(void)
{
    TEST_ASSERT_TRUE(startInterface(json, ttf, "Test"));
    resizeInterface(WIDTH, HEIGHT, 1);
}

void tearDown(void) { stopInterface(); }

static int pictures_of(ImageName image, Picture *found)
{
    Picture pictures[MAX_PICTURES];
    int count = buildPictures(pictures), matches = 0;
    for (int i = 0; i < count; i++)
        if (pictures[i].image == image) { *found = pictures[i]; matches++; }
    return matches;
}

static bool is_dino_shown(void) { Picture p; return pictures_of(IMAGE_SKIN, &p) == 1; }
static bool is_clock_shown(void) { Picture p; return pictures_of(IMAGE_CLOCK, &p) == 1; }

// How far across the scene the dinosaur or clock reaches, to tell poses apart.
static float pose(void)
{
    Picture picture;
    float sum = 0;
    TEST_ASSERT_TRUE(pictures_of(isClock() ? IMAGE_CLOCK : IMAGE_SKIN, &picture));
    const float *positions = WithBones_Sprite_Mesh_getVertexBuffer(picture.mesh);
    const float *coordinates = WithBones_Sprite_Mesh_getTexCoordBuffer(picture.mesh);
    int count = WithBones_Sprite_Mesh_vertexCount(picture.mesh);
    for (int i = 0; i < count; i++) sum += positions[3 * i] + 2 * positions[3 * i + 1] + 1000 * coordinates[2 * i];
    return sum;
}

typedef enum { WALK, JUMP, RUN, CLOCK, EXPLODE, RAIN, PLAY, BUTTONS } Button;

// Finds the buttons by moving over the window and watching for controls. They are
// in reading order, and the timeline comes last.
typedef struct { float left, right, top, bottom; } Box;
static int find_controls(float width, float height, Box boxes[16])
{
    int count = 0;
    for (float y = 1; y < height; y += 2) {
        for (float x = 1; x < width; x += 2) {
            movePointer(x, y);
            if (!isPointerOnControl()) continue;
            int i = 0;
            while (i < count && !(x >= boxes[i].left - 3 && x <= boxes[i].right + 3 && y <= boxes[i].bottom + 3)) i++;
            if (i == count) {
                TEST_ASSERT_TRUE(count < 16);
                boxes[count++] = (Box){x, x, y, y};
            }
            boxes[i].right = fmaxf(boxes[i].right, x);
            boxes[i].bottom = y;
        }
    }
    forgetPointer();
    return count;
}

static Box boxes[16];
static float middle_x(int i) { return (boxes[i].left + boxes[i].right) / 2; }
static float middle_y(int i) { return (boxes[i].top + boxes[i].bottom) / 2; }

static void click(int i)
{
    pressPointer(middle_x(i), middle_y(i));
    releasePointer(middle_x(i), middle_y(i));
}

static void test_shows_every_control_inside_the_window(void)
{
    const float sizes[][2] = {{1000, 860}, {1920, 1080}, {390, 760}, {760, 390}, {320, 568}};
    for (int s = 0; s < 5; s++) {
        resizeInterface(sizes[s][0], sizes[s][1], 2);
        TEST_ASSERT_EQUAL_INT(BUTTONS + 1, find_controls(sizes[s][0], sizes[s][1], boxes));
        for (int i = 0; i < BUTTONS; i++) {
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
    TEST_ASSERT_TRUE(isRaining());
    click(RAIN);
    TEST_ASSERT_FALSE(isRaining());
    click(WALK);
    TEST_ASSERT_EQUAL_FLOAT(walk, pose());
}

static void test_explode_hides_the_subject_until_it_settles(void)
{
    find_controls(WIDTH, HEIGHT, boxes);
    click(EXPLODE);
    TEST_ASSERT_FALSE(is_dino_shown());
    for (int i = 0; i < 40; i++) advanceInterface(0.1f);
    TEST_ASSERT_TRUE(is_dino_shown());
}

static void test_sliding_off_a_button_cancels_it(void)
{
    find_controls(WIDTH, HEIGHT, boxes);
    pressPointer(middle_x(CLOCK), middle_y(CLOCK));
    releasePointer(middle_x(CLOCK), 5);
    TEST_ASSERT_FALSE(isClock());
    pressPointer(middle_x(CLOCK), middle_y(CLOCK));
    releasePointer(middle_x(RAIN), middle_y(RAIN));
    TEST_ASSERT_FALSE(isClock() || isRaining());
    pressPointer(5, 5);
    releasePointer(middle_x(CLOCK), middle_y(CLOCK));
    TEST_ASSERT_FALSE(isClock());
    pressPointer(middle_x(CLOCK), middle_y(CLOCK));
    forgetPointer();
    releasePointer(middle_x(CLOCK), middle_y(CLOCK));
    TEST_ASSERT_FALSE(isClock());
}

static void test_dragging_the_timeline_moves_and_pauses(void)
{
    find_controls(WIDTH, HEIGHT, boxes);
    float start = pose();
    pressPointer(middle_x(BUTTONS), middle_y(BUTTONS));
    float halfway = pose();
    TEST_ASSERT_TRUE(halfway != start);
    // The drag carries on away from the track, and stops at its ends.
    movePointer(-500, 5);
    TEST_ASSERT_EQUAL_FLOAT(start, pose());
    movePointer(middle_x(BUTTONS), 5);
    TEST_ASSERT_EQUAL_FLOAT(halfway, pose());
    releasePointer(middle_x(BUTTONS), 5);
    movePointer(-500, 5);
    advanceInterface(0.1f);
    TEST_ASSERT_EQUAL_FLOAT(halfway, pose());
    click(PLAY);
    advanceInterface(0.1f);
    TEST_ASSERT_TRUE(pose() != halfway);
}

static void test_clock_has_no_timeline(void)
{
    pressKey('4');
    TEST_ASSERT_EQUAL_INT(BUTTONS, find_controls(WIDTH, HEIGHT, boxes));
}

static void test_keys_match_the_buttons(void)
{
    pressKey('4');
    TEST_ASSERT_TRUE(isClock() && isRaining());
    pressKey('R');
    TEST_ASSERT_FALSE(isRaining());
    pressKey(' ');
    float paused = pose();
    advanceInterface(0.1f);
    TEST_ASSERT_EQUAL_FLOAT(paused, pose());
    pressKey('>');
    TEST_ASSERT_TRUE(pose() != paused);
    pressKey('X');
    TEST_ASSERT_TRUE(isExploding());
}

static void test_text_is_baked_again_only_when_its_size_changes(void)
{
    int title = imageVersion(IMAGE_TITLE), clock = imageVersion(IMAGE_CLOCK);
    resizeInterface(WIDTH, HEIGHT, 1);
    TEST_ASSERT_EQUAL_INT(title, imageVersion(IMAGE_TITLE));
    resizeInterface(WIDTH, HEIGHT, 2);
    TEST_ASSERT_TRUE(imageVersion(IMAGE_TITLE) > title && imageVersion(IMAGE_CLOCK) > clock);
    TEST_ASSERT_TRUE(is_dino_shown());
}

static void test_survives_silly_sizes(void)
{
    const float sizes[] = {-1, 0, 0.5f, 1, 50, 20000};
    for (int i = 0; i < 36; i++) {
        resizeInterface(sizes[i / 6], sizes[i % 6], i % 5);
        WithBones_Rect view = visibleRect();
        TEST_ASSERT_TRUE(isfinite(view.size.width) && view.size.width > 0 && view.size.height > 0);
        for (ImageName image = IMAGE_TITLE; image < IMAGE_COUNT; image++) TEST_ASSERT_NOT_NULL(imagePixels(image).pixels);
        is_dino_shown();
    }
}

static bool read_file(const char *path, char *buffer, size_t size)
{
    FILE *file = fopen(path, "rb");
    size_t length = file ? fread(buffer, 1, size - 1, file) : 0;
    if (file) fclose(file);
    return length > 0 && length < size - 1;
}

int main(void)
{
    if (!read_file("viewer/viewer-shared/assets/dino.json", json, sizeof(json)) ||
        !read_file("viewer/viewer-shared/assets/TitanOne-Regular.ttf", ttf, sizeof(ttf))) {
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
    return UNITY_END();
}
