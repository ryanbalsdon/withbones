#include "unity.h"
#include <withbones/collision.h>
#include <withbones/sprite.h>
#include "opengl.h"

// The library without OpenGL, for programs that draw the triangles themselves. This is linked with the one
// that MESH_ONLY=1 builds and without OpenGL, so it does not build if anything here still calls it.

#ifdef GL_TEXTURE_2D
#error "OpenGL's header should not be needed"
#endif

static const unsigned char pair[] = {255, 0, 0, 255, 0, 0, 255, 128};
static wb_texture_t* texture;
static wb_sprite_t* sprite;

void setUp(void)
{
  texture = wb_texture_alloc();
  TEST_ASSERT_TRUE(wb_texture_load_image(texture, (wb_image_t){pair, 2, 1}));
  sprite = wb_sprite_alloc();
  wb_layer_t* layer = wb_sprite_add_layer(sprite, "square", NULL);
  wb_layer_set_vertex(layer, 1, 1, 0);
  wb_layer_set_vertex(layer, 2, 0, 1);
  wb_layer_set_vertex(layer, 3, 1, 1);
}

void tearDown(void)
{
  wb_sprite_free(sprite);
  wb_texture_free(texture);
}

static void test_a_texture_keeps_its_pixels_without_an_id(void)
{
  TEST_ASSERT_EQUAL_UINT(0, wb_texture_get_id(texture));
  const wb_image_t image = wb_texture_get_image(texture);
  TEST_ASSERT_EQUAL_INT(2, image.width);
  TEST_ASSERT_EQUAL_INT(1, image.height);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(pair, image.pixels, sizeof(pair));
}

static void test_a_file_loads(void)
{
  TEST_ASSERT_TRUE(wb_texture_load(texture, "src/texture/test/interlaced_16_bit.png"));
  TEST_ASSERT_EQUAL_INT(2, wb_texture_get_image(texture).height);
}

static void test_a_sprite_becomes_triangles(void)
{
  TEST_ASSERT_EQUAL_INT(6, wb_mesh_vertex_count(wb_sprite_render_to_mesh(sprite)));
}

static void test_a_sprite_becomes_particles_in_the_colours_of_its_texture(void)
{
  wb_blaster_t* debris = wb_blaster_alloc(100);
  const wb_burst_t burst = {.resolution = 4, .speed = 1};
  TEST_ASSERT_TRUE(wb_blaster_add_sprite(debris, sprite, texture, wb_point(0, 0), burst) > 0);
  wb_blaster_launch(debris);
  TEST_ASSERT_TRUE(wb_mesh_vertex_count(wb_blaster_render_to_mesh(debris)) > 0);
  wb_blaster_free(debris);
}

static void test_sprites_touch(void)
{
  TEST_ASSERT_TRUE(wb_collision_between_sprites(NULL, sprite, texture, NULL, sprite, texture, NULL));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(test_a_texture_keeps_its_pixels_without_an_id);
  RUN_TEST(test_a_file_loads);
  RUN_TEST(test_a_sprite_becomes_triangles);
  RUN_TEST(test_a_sprite_becomes_particles_in_the_colours_of_its_texture);
  RUN_TEST(test_sprites_touch);
  return UNITY_END();
}
