// A demo of WithBones. A dinosaur walks in the rain, under the library's name.
//
// load_dino, load_rain and load_title each set up one thing. draw_frame then moves and
// draws them all. The same code runs in a window and, through Emscripten, on a web page.

#include <GLFW/glfw3.h>
#include <withbones/collision.h>
#include <withbones/font.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

enum { WIDTH = 1000, HEIGHT = 750, GROUND = 150 };

static GLFWwindow* window;

static wb_sprite_t* dino;
static wb_texture_t* dino_texture;
static const wb_point_t dino_corner = {250, 80}; // its lower left

static wb_blaster_t* rain;
static wb_texture_t* drop_texture;

static wb_mesh_t* title;
static wb_texture_t* title_texture;

static bool open_window(void);
static bool load_dino(void);
static bool load_rain(void);
static bool load_title(void);
static void draw_frame(void);
static char* read_file(const char* path);

int main(void)
{
  if (!open_window()) return 1;
  if (!load_dino() || !load_rain() || !load_title())
  {
    fprintf(stderr, "Cannot load viewer/assets. Run this from the top folder.\n");
    return 1;
  }
#ifdef __EMSCRIPTEN__
  emscripten_set_main_loop(draw_frame, 0, true); // the browser asks for each frame
#else
  while (!glfwWindowShouldClose(window))
    draw_frame();
#endif
  return 0;
}

// ---- Load ----

static bool load_dino(void)
{
  dino_texture = wb_texture_alloc();
  if (!wb_texture_load(dino_texture, "viewer/assets/dino_red.png")) return false;

  char* json = read_file("viewer/assets/dino.json");
  dino = wb_sprite_alloc();
  if (wb_sprite_load(dino, json) == NULL) return false;
  free(json);

  // The base layout puts the bones in place and the walk moves them from there.
  wb_sprite_reset_animation_selection(dino, "Base Layout");
  wb_sprite_add_animation_selection(dino, "walk", 0);
  wb_sprite_set_scale(dino, 500);
  return true;
}

static bool load_rain(void)
{
  drop_texture = wb_texture_alloc();
  if (!wb_texture_load(drop_texture, "viewer/assets/particle.png")) return false;

  rain = wb_blaster_alloc(1000);
  if (rain == NULL) return false;
  wb_blaster_settings_t* settings = wb_blaster_settings(rain);
  settings->life = 0.6f; // in seconds, once a drop has hit something
  settings->size_scale = 2;
  settings->launches_per_second = 300;
  settings->gravity.x = 100;
  settings->gravity.y = -900;
  settings->floor_position.y = GROUND;
  settings->floor_normal.y = 1;
  settings->floor_bounciness = 0.35f;
  return wb_blaster_add_rain(rain, wb_point(0, HEIGHT), wb_point(WIDTH, HEIGHT), 1000) > 0;
}

static bool load_title(void)
{
  // The font lives in this memory, and its image holds only the letters listed.
  static unsigned char memory[1 << 20]; // 1 MB but released when loading is done
  char* ttf = read_file("viewer/assets/TitanOne-Regular.ttf");
  wb_font_t* font = wb_font_bake(memory, sizeof(memory), ttf, 60, "WithBones");
  if (font == NULL) return false;

  title_texture = wb_texture_alloc();
  title = wb_mesh_alloc();
  const wb_colour_t cream = {1, 0.9f, 0.72f, 1};
  wb_font_add_text(font, title, "WithBones", 60, wb_point(30, HEIGHT - 70), cream, NULL);
  return wb_texture_load_image(title_texture, wb_font_get_image(font));
}

// ---- Every frame ----

static void draw_frame(void)
{
  static double last;
  double now = glfwGetTime();
  wb_blaster_advance_time(rain, now - last);
  last = now;
  // Start the walk again each time it ends.
  wb_sprite_set_time(dino, fmod(now, wb_sprite_get_animation_length(dino, "walk")));

  // Drops that hit the dinosaur bounce off it, and then start to age.
  const wb_matrix_t placement = wb_matrix_move(dino_corner);
  const wb_bounce_t bounce = {.bounciness = 0.3f, .end_immortality = true};
  wb_collision_bounce_off_sprite(rain, NULL, dino, dino_texture, &placement, bounce);

  glClear(GL_COLOR_BUFFER_BIT);
  wb_mesh_render_with_tex_id(title, wb_texture_get_id(title_texture));
  wb_sprite_render_at_point(dino, dino_texture, dino_corner);
  wb_blaster_render(rain, drop_texture);
  glfwSwapBuffers(window);
  glfwPollEvents();
}

// ---- Helpers ----

static bool open_window(void)
{
  if (!glfwInit()) return false;
  glfwWindowHint(GLFW_RESIZABLE, false);
  window = glfwCreateWindow(WIDTH, HEIGHT, "WithBones", NULL, NULL);
  if (window == NULL) return false;
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  // What the library expects from OpenGL. Its colours are already multiplied by alpha.
  glMatrixMode(GL_PROJECTION);
  glOrtho(0, WIDTH, 0, HEIGHT, -1, 1);
  glMatrixMode(GL_MODELVIEW);
  glClearColor(0.11f, 0.14f, 0.16f, 1);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_TEXTURE_2D);
  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  return true;
}

static char* read_file(const char* path)
{
  FILE* file = fopen(path, "rb");
  if (file == NULL) return NULL;
  fseek(file, 0, SEEK_END);
  long size = ftell(file);
  rewind(file);
  char* contents = calloc(1, size + 1);
  if (contents != NULL) fread(contents, 1, size, file);
  fclose(file);
  return contents;
}
