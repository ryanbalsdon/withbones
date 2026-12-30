#include "unity.h"
#include <withbones/collision.h>
#include <withbones/sprite.h>
#include "opengl.h"
#include <stdio.h>
#include <string.h>

// Textures, and what is done with them. The functions below stand in for OpenGL and write down what they
// are asked to do, so these tests need neither a window nor a graphics card.

static GLuint bound, newest;
static int deleted;
static unsigned char uploaded[4 * 1024 * 1024];
static int uploaded_width, uploaded_height;
static const GLfloat *positions, *uvs, *colours;
static int drawn, matrices;
static bool colours_enabled;
static float moved_x, moved_y, current_colour[4];

void glGenTextures(GLsizei count, GLuint* ids)
{
  *ids = ++newest;
}

void glDeleteTextures(GLsizei count, const GLuint* ids)
{
  TEST_ASSERT_EQUAL_INT(1, count);
  TEST_ASSERT_TRUE(*ids != 0);
  deleted++;
}

void glBindTexture(GLenum target, GLuint id)
{
  bound = id;
}

void glGetIntegerv(GLenum name, GLint* value)
{
  TEST_ASSERT_EQUAL_INT(GL_TEXTURE_BINDING_2D, name);
  *value = bound;
}

void glTexImage2D(GLenum target, GLint level, GLint kept, GLsizei width, GLsizei height, GLint border,
                  GLenum format, GLenum type, const GLvoid* pixels)
{
  if (level != 0) return;
  uploaded_width = width;
  uploaded_height = height;
  if ((size_t)width * height * 4 <= sizeof(uploaded)) memcpy(uploaded, pixels, (size_t)width * height * 4);
}

void glTexParameteri(GLenum target, GLenum name, GLint value)
{
}

GLenum glGetError(void)
{
  return GL_NO_ERROR;
}

void glVertexPointer(GLint size, GLenum type, GLsizei stride, const GLvoid* values)
{
  TEST_ASSERT_EQUAL_INT(3, size);
  TEST_ASSERT_EQUAL_INT(0, stride);
  positions = values;
}

void glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const GLvoid* values)
{
  TEST_ASSERT_EQUAL_INT(2, size);
  TEST_ASSERT_EQUAL_INT(0, stride);
  uvs = values;
}

void glColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid* values)
{
  TEST_ASSERT_EQUAL_INT(4, size);
  TEST_ASSERT_EQUAL_INT(0, stride);
  colours = values;
}

void glEnableClientState(GLenum array)
{
  if (array == GL_COLOR_ARRAY) colours_enabled = true;
}

void glDisableClientState(GLenum array)
{
  if (array == GL_COLOR_ARRAY) colours_enabled = false;
}

void glDrawArrays(GLenum mode, GLint first, GLsizei count)
{
  TEST_ASSERT_EQUAL_INT(GL_TRIANGLES, mode);
  TEST_ASSERT_EQUAL_INT(0, first);
  TEST_ASSERT_TRUE(colours_enabled);
  drawn = count;
}

void glPushMatrix(void)
{
  matrices++;
}

void glPopMatrix(void)
{
  matrices--;
}

void glTranslatef(GLfloat x, GLfloat y, GLfloat z)
{
  moved_x = x;
  moved_y = y;
}

void glColor4f(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha)
{
  current_colour[0] = red;
  current_colour[1] = green;
  current_colour[2] = blue;
  current_colour[3] = alpha;
}

static wb_texture_t* texture;

void setUp(void)
{
  bound = 77;
  deleted = drawn = matrices = 0;
  texture = wb_texture_alloc();
  TEST_ASSERT_NOT_NULL(texture);
}

void tearDown(void)
{
  texture = wb_texture_free(texture);
  TEST_ASSERT_NULL(texture);
}

// clang-format off
static const unsigned char pair[] = {200, 100, 40, 255,  200, 100, 40, 51};
// clang-format on

static void test_no_texture_has_no_id_and_an_empty_image(void)
{
  TEST_ASSERT_EQUAL_UINT(0, wb_texture_get_id(NULL));
  TEST_ASSERT_NULL(wb_texture_get_image(NULL).pixels);
  TEST_ASSERT_EQUAL_UINT(0, wb_texture_get_id(texture));
  TEST_ASSERT_NULL(wb_texture_get_image(texture).pixels);
}

static void test_opengl_gets_colours_multiplied_by_alpha(void)
{
  TEST_ASSERT_TRUE(wb_texture_load_image(texture, (wb_image_t){pair, 2, 1}));
  const unsigned char multiplied[] = {200, 100, 40, 255, 40, 20, 8, 51};
  TEST_ASSERT_EQUAL_UINT(newest, wb_texture_get_id(texture));
  TEST_ASSERT_EQUAL_INT(2, uploaded_width);
  TEST_ASSERT_EQUAL_INT(1, uploaded_height);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(multiplied, uploaded, 8);
}

static void test_texture_keeps_its_own_copy_of_the_image(void)
{
  unsigned char borrowed[8];
  memcpy(borrowed, pair, sizeof(pair));
  wb_texture_load_image(texture, (wb_image_t){borrowed, 2, 1});
  memset(borrowed, 0, sizeof(borrowed));
  wb_image_t image = wb_texture_get_image(texture);
  TEST_ASSERT_EQUAL_INT(2, image.width);
  TEST_ASSERT_EQUAL_INT(1, image.height);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(pair, image.pixels, 8);
}

static void test_loading_leaves_the_current_texture_bound(void)
{
  wb_texture_load_image(texture, (wb_image_t){pair, 2, 1});
  TEST_ASSERT_EQUAL_UINT(77, bound);
}

static void test_loading_again_replaces_the_old_texture(void)
{
  wb_texture_load_image(texture, (wb_image_t){pair, 2, 1});
  wb_texture_load_image(texture, (wb_image_t){pair, 1, 1});
  TEST_ASSERT_EQUAL_INT(1, deleted);
  TEST_ASSERT_EQUAL_INT(1, wb_texture_get_image(texture).width);
}

static void test_images_without_pixels_or_a_size_do_not_load(void)
{
  const wb_image_t unusable[] = {{NULL, 1, 1}, {pair, 0, 1}, {pair, 1, 0}};
  for (int i = 0; i < 3; i++)
  {
    TEST_ASSERT_FALSE(wb_texture_load_image(texture, unusable[i]));
    TEST_ASSERT_EQUAL_UINT(0, wb_texture_get_id(texture));
    TEST_ASSERT_NULL(wb_texture_get_image(texture).pixels);
  }
}

// Run from the repository root.
static void test_loads_a_png(void)
{
  TEST_ASSERT_TRUE(wb_texture_load(texture, "viewer/assets/dino_red.png"));
  wb_image_t image = wb_texture_get_image(texture);
  TEST_ASSERT_TRUE(wb_texture_get_id(texture) != 0);
  TEST_ASSERT_TRUE(image.width > 1 && image.height > 1);
  int solid = 0, clear = 0;
  for (int i = 0; i < image.width * image.height; i++)
  {
    solid += image.pixels[4 * i + 3] == 255;
    clear += image.pixels[4 * i + 3] == 0;
  }
  TEST_ASSERT_TRUE(solid > 1000 && clear > 1000);
}

// It is red, apart from its lower right pixel, which is half as bright and half blue.
static void test_loads_an_interlaced_png_with_16_bits(void)
{
  TEST_ASSERT_TRUE(wb_texture_load(texture, "src/texture/test/interlaced_16_bit.png"));
  wb_image_t image = wb_texture_get_image(texture);
  TEST_ASSERT_EQUAL_INT(2, image.width);
  TEST_ASSERT_EQUAL_INT(2, image.height);
  const unsigned char red[] = {255, 0, 0, 255}, purple[] = {128, 0, 128, 255};
  for (int i = 0; i < 3; i++)
    TEST_ASSERT_EQUAL_UINT8_ARRAY(red, &image.pixels[4 * i], 4);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(purple, &image.pixels[12], 4);
}

static void test_missing_file_empties_the_texture(void)
{
  wb_texture_load_image(texture, (wb_image_t){pair, 2, 1});
  TEST_ASSERT_FALSE(wb_texture_load(texture, "missing.png"));
  TEST_ASSERT_EQUAL_UINT(0, wb_texture_get_id(texture));
  TEST_ASSERT_NULL(wb_texture_get_image(texture).pixels);
}

static void test_mesh_is_drawn_with_the_texture(void)
{
  wb_mesh_t* mesh = wb_mesh_alloc();
  wb_mesh_add_rect(mesh, wb_rect(0, 0, 1, 1), (wb_colour_t){1, 0, 0, 1});
  wb_mesh_render_with_tex_id(mesh, 5);
  TEST_ASSERT_EQUAL_UINT(5, bound);
  TEST_ASSERT_EQUAL_INT(6, drawn);
  TEST_ASSERT_EQUAL_PTR(wb_mesh_get_positions(mesh), positions);
  TEST_ASSERT_EQUAL_PTR(wb_mesh_get_uvs(mesh), uvs);
  TEST_ASSERT_EQUAL_PTR(wb_mesh_get_colours(mesh), colours);
  TEST_ASSERT_FALSE(colours_enabled);
  wb_mesh_free(mesh);
}

static void test_sprite_is_drawn_where_it_is_asked_to_be(void)
{
  wb_sprite_t* sprite = wb_sprite_alloc();
  wb_layer_set_vertex(wb_sprite_add_layer(sprite, "body", NULL), 0, 1, 1);
  wb_texture_load_image(texture, (wb_image_t){pair, 2, 1});
  wb_sprite_render_at_point(sprite, texture, wb_point(30, 40));
  TEST_ASSERT_EQUAL_FLOAT(30, moved_x);
  TEST_ASSERT_EQUAL_FLOAT(40, moved_y);
  TEST_ASSERT_EQUAL_INT(0, matrices);
  TEST_ASSERT_EQUAL_INT(6, drawn);
  TEST_ASSERT_EQUAL_UINT(wb_texture_get_id(texture), bound);
  wb_sprite_free(sprite);
}

static void test_particles_are_drawn_only_when_there_are_some(void)
{
  wb_blaster_t* blaster = wb_blaster_alloc(4);
  wb_blaster_render(blaster, NULL);
  TEST_ASSERT_EQUAL_INT(0, drawn);
  wb_blaster_add_cannon(blaster, (wb_cannon_t){.size = 1});
  wb_blaster_launch(blaster);
  wb_blaster_render(blaster, NULL);
  TEST_ASSERT_EQUAL_INT(6, drawn);
  TEST_ASSERT_EQUAL_UINT(0, bound);
  TEST_ASSERT_EACH_EQUAL_FLOAT(1, current_colour, 4);
  wb_blaster_free(blaster);
}

// Four pixels wide and high, centred on its placement. Only its left half is visible.
static void load_half_visible(void)
{
  unsigned char pixels[4 * 4 * 4];
  for (int i = 0; i < 4 * 4; i++)
  {
    pixels[4 * i] = pixels[4 * i + 1] = pixels[4 * i + 2] = 255;
    pixels[4 * i + 3] = i % 4 < 2 ? 255 : 0;
  }
  TEST_ASSERT_TRUE(wb_texture_load_image(texture, (wb_image_t){pixels, 4, 4}));
}

static void test_textures_collide_where_they_are_visible(void)
{
  load_half_visible();
  // The second one's visible half starts 2 to the left of its middle.
  wb_matrix_t near = wb_matrix_move(wb_point(1.5f, 0)), far = wb_matrix_move(wb_point(3, 0));
  wb_collision_t collision;
  TEST_ASSERT_TRUE(wb_collision_between_textures(&collision, texture, NULL, texture, &near));
  TEST_ASSERT_FLOAT_WITHIN(0.3f, -0.25f, collision.point.x);
  TEST_ASSERT_FALSE(wb_collision_between_textures(NULL, texture, NULL, texture, &far));
  wb_matrix_t away = wb_matrix_move(wb_point(0, 9));
  TEST_ASSERT_FALSE(wb_collision_between_textures(NULL, texture, NULL, texture, &away));
}

static void test_textures_collide_with_sprites_where_both_are_visible(void)
{
  load_half_visible();
  wb_sprite_t* sprite = wb_sprite_alloc();
  wb_layer_t* layer = wb_sprite_add_layer(sprite, "body", NULL);
  for (int i = 0; i < 4; i++)
    wb_layer_set_vertex(layer, i, i % 2, i / 2);
  wb_matrix_t left = wb_matrix_move(wb_point(-1.5f, 0)), right = wb_matrix_move(wb_point(0.5f, 0));
  TEST_ASSERT_TRUE(wb_collision_between_texture_and_sprite(NULL, texture, NULL, sprite, NULL, &left));
  TEST_ASSERT_FALSE(wb_collision_between_texture_and_sprite(NULL, texture, NULL, sprite, NULL, &right));
  // Wearing the texture, only the left half of the sprite is left to touch.
  wb_matrix_t edge = wb_matrix_move(wb_point(-2.7f, 0));
  TEST_ASSERT_TRUE(wb_collision_between_texture_and_sprite(NULL, texture, NULL, sprite, NULL, &edge));
  TEST_ASSERT_FALSE(wb_collision_between_texture_and_sprite(NULL, texture, NULL, sprite, texture, &edge));
  wb_sprite_free(sprite);
}

static void test_particles_bounce_off_the_visible_part_of_a_texture(void)
{
  load_half_visible();
  wb_blaster_t* drops = wb_blaster_alloc(2);
  wb_blaster_add_cannon(drops, (wb_cannon_t){.position = {-1, 2.1f}, .velocity = {0, -6}, .size = 0.5f});
  wb_blaster_add_cannon(drops, (wb_cannon_t){.position = {1, 2.1f}, .velocity = {0, -6}, .size = 0.5f});
  wb_blaster_launch(drops);
  TEST_ASSERT_EQUAL_INT(1, wb_collision_bounce_off_texture(drops, NULL, texture, NULL, (wb_bounce_t){0.5f}));
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 3, wb_blaster_particles(drops)[0].velocity.y);
  TEST_ASSERT_EQUAL_FLOAT(-6, wb_blaster_particles(drops)[1].velocity.y);
  wb_blaster_free(drops);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_no_texture_has_no_id_and_an_empty_image);
  RUN_TEST(test_opengl_gets_colours_multiplied_by_alpha);
  RUN_TEST(test_texture_keeps_its_own_copy_of_the_image);
  RUN_TEST(test_loading_leaves_the_current_texture_bound);
  RUN_TEST(test_loading_again_replaces_the_old_texture);
  RUN_TEST(test_images_without_pixels_or_a_size_do_not_load);
  RUN_TEST(test_loads_a_png);
  RUN_TEST(test_loads_an_interlaced_png_with_16_bits);
  RUN_TEST(test_missing_file_empties_the_texture);
  RUN_TEST(test_mesh_is_drawn_with_the_texture);
  RUN_TEST(test_sprite_is_drawn_where_it_is_asked_to_be);
  RUN_TEST(test_particles_are_drawn_only_when_there_are_some);
  RUN_TEST(test_textures_collide_where_they_are_visible);
  RUN_TEST(test_textures_collide_with_sprites_where_both_are_visible);
  RUN_TEST(test_particles_bounce_off_the_visible_part_of_a_texture);
  return UNITY_END();
}
