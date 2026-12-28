// See stage.h.
//
// Both functions draw the same way, with draw_sprite. The window has a strip along the top for
// the library's name, and what is below it is exactly the saved picture.

#include "stage.h"
#include "file.h"
#include <GLFW/glfw3.h>
#include <withbones/font.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../vendor/stb/stb_image_write.h"
#pragma GCC diagnostic pop

enum { SIZE = 800, MARGIN = 40, TITLE_HEIGHT = 80 };

static GLFWwindow* window;
static wb_texture_t* texture;
static wb_point_t lower_left; // where to draw the sprite so that it fits

static wb_mesh_t* title;
static wb_texture_t* title_texture;

static bool open_hidden(void);
static bool open_window(int height, bool is_visible);
static void close_window(void);
static bool load_image(const char* path);
static void load_title(void);
static bool fit_sprite(wb_sprite_t* sprite, pose_t pose);
static wb_rect_t find_bounds(wb_sprite_t* sprite, float time);
static void draw_sprite(wb_sprite_t* sprite, float time);
static bool save_pixels(const char* path);

// ---- Save a picture ----

bool stage_save_picture(wb_sprite_t* sprite, const char* image, pose_t pose, const char* save)
{
  if (!open_hidden())
  {
    fprintf(stderr, "Cannot start OpenGL, which draws the picture\n");
    return false;
  }
  bool worked = load_image(image) && fit_sprite(sprite, pose);
  if (worked)
  {
    draw_sprite(sprite, pose.time);
    worked = save_pixels(save);
  }
  close_window();
  return worked;
}

// ---- Show it in a window ----

bool stage_show_window(wb_sprite_t* sprite, const char* path, const char* image, pose_t pose, bool is_paused)
{
  if (!open_window(SIZE + TITLE_HEIGHT, true))
  {
    fprintf(stderr, "Cannot open a window. --save and --info do not need one.\n");
    return false;
  }
  if (!load_image(image) || !fit_sprite(sprite, pose))
  {
    close_window();
    return false;
  }
  char names[256];
  snprintf(names, sizeof(names), "%s - %s", file_name(path), file_name(image));
  glfwSetWindowTitle(window, names);
  load_title();

  float length = wb_sprite_get_animation_length(sprite, pose.animation);
  while (!glfwWindowShouldClose(window))
  {
    // Start again each time it ends, even if the animation itself does not loop.
    if (!is_paused && length > 0) pose.time = fmod(glfwGetTime(), length);
    draw_sprite(sprite, pose.time);
    wb_mesh_render_with_tex_id(title, wb_texture_get_id(title_texture));
    glfwSwapBuffers(window);
    glfwPollEvents();
  }
  close_window();
  return true;
}

// ---- Draw ----

static void draw_sprite(wb_sprite_t* sprite, float time)
{
  wb_sprite_set_time(sprite, time);
  glClear(GL_COLOR_BUFFER_BIT);
  wb_sprite_render_at_point(sprite, texture, lower_left);
}

// Chooses the animation, and a scale and place where all of it fits. Pictures of different
// moments in one animation can then be compared, because only the pose changes.
static bool fit_sprite(wb_sprite_t* sprite, pose_t pose)
{
  wb_sprite_reset_animation_selection(sprite, pose.animation);
  wb_rect_t bounds = find_bounds(sprite, pose.time);
  float length = wb_sprite_get_animation_length(sprite, pose.animation);
  const int moments = 100;
  for (int i = 0; i <= moments && length > 0; i++)
  {
    wb_rect_t more = find_bounds(sprite, length * i / moments);
    float right = fmaxf(bounds.origin.x + bounds.size.width, more.origin.x + more.size.width);
    float top = fmaxf(bounds.origin.y + bounds.size.height, more.origin.y + more.size.height);
    float left = fminf(bounds.origin.x, more.origin.x), bottom = fminf(bounds.origin.y, more.origin.y);
    bounds = wb_rect(left, bottom, right - left, top - bottom);
  }

  float longest = fmaxf(bounds.size.width, bounds.size.height);
  if (!isfinite(longest) || longest <= 0)
  {
    fprintf(stderr, "There is nothing to draw. Is every layer hidden, or without a size?\n");
    return false;
  }
  float scale = (SIZE - 2 * MARGIN) / longest;
  wb_sprite_set_scale(sprite, wb_sprite_get_scale(sprite) * scale);
  lower_left.x = SIZE / 2.0f - (bounds.origin.x + bounds.size.width / 2) * scale;
  lower_left.y = SIZE / 2.0f - (bounds.origin.y + bounds.size.height / 2) * scale;
  return true;
}

static wb_rect_t find_bounds(wb_sprite_t* sprite, float time)
{
  wb_sprite_set_time(sprite, time);
  return wb_mesh_bounds(wb_sprite_render_to_mesh(sprite));
}

static bool save_pixels(const char* path)
{
  static unsigned char pixels[SIZE * SIZE * 3];
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, SIZE, SIZE, GL_RGB, GL_UNSIGNED_BYTE, pixels);
  stbi_flip_vertically_on_write(true); // OpenGL starts from the bottom row
  if (stbi_write_png(path, SIZE, SIZE, 3, pixels, SIZE * 3) != 0) return true;
  fprintf(stderr, "%s: cannot write this file\n", path);
  return false;
}

// ---- Load ----

static bool load_image(const char* path)
{
  texture = wb_texture_alloc();
  return texture != NULL && wb_texture_load(texture, path); // this prints what is wrong
}

// The name is only decoration, so the window works without it. Then the mesh stays empty.
static void load_title(void)
{
  title = wb_mesh_alloc();
  title_texture = wb_texture_alloc();
  char* ttf = file_read(VIEWER_FONT);
  if (ttf == NULL) return;
  static unsigned char memory[1 << 20];
  wb_font_t* font = wb_font_bake(memory, sizeof(memory), ttf, 48, "WithBones");
  if (font != NULL)
  {
    const wb_colour_t cream = {1, 0.9f, 0.72f, 1};
    wb_font_add_text(font, title, "WithBones", 48, wb_point(24, SIZE + 24), cream, NULL);
    wb_texture_load_image(title_texture, wb_font_get_image(font));
  }
  free(ttf);
}

// ---- The window ----

// Tries to do without a screen. That works with EGL, which most Linux systems have. A Mac does
// not, so there it makes a window that is never shown.
static bool open_hidden(void)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  if (open_window(SIZE, false)) return true;
  glfwInitHint(GLFW_PLATFORM, GLFW_ANY_PLATFORM);
  glfwInitHint(GLFW_COCOA_MENUBAR, false); // stay out of the Dock
  return open_window(SIZE, false);
}

static bool open_window(int height, bool is_visible)
{
  if (!glfwInit()) return false;
  glfwWindowHint(GLFW_VISIBLE, is_visible);
  glfwWindowHint(GLFW_RESIZABLE, false);
  if (!is_visible)
  {
    glfwWindowHint(GLFW_CONTEXT_CREATION_API,
                   glfwGetPlatform() == GLFW_PLATFORM_NULL ? GLFW_EGL_CONTEXT_API : GLFW_NATIVE_CONTEXT_API);
    glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, false); // one pixel for each point, on any screen
  }
  window = glfwCreateWindow(SIZE, height, "WithBones", NULL, NULL);
  if (window == NULL)
  {
    glfwTerminate();
    return false;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  // What the library expects from OpenGL. Its colours are already multiplied by alpha.
  glMatrixMode(GL_PROJECTION);
  glOrtho(0, SIZE, 0, height, -1, 1);
  glMatrixMode(GL_MODELVIEW);
  glClearColor(0.11f, 0.14f, 0.16f, 1);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_TEXTURE_2D);
  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  return true;
}

static void close_window(void)
{
  // Textures have to go before OpenGL does.
  texture = wb_texture_free(texture);
  title_texture = wb_texture_free(title_texture);
  title = wb_mesh_free(title);
  glfwTerminate();
  window = NULL;
}
