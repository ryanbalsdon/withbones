// See stage.h.
//
// Both functions draw the same way, with draw_sprite. It puts the sprite in the middle, as large
// as it can be. In a window it does so again for every frame, because the size can change.

#include "stage.h"
#include "file.h"
#include <GLFW/glfw3.h>
#include <withbones/edit.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../vendor/stb/stb_image.h"
#include "../vendor/stb/stb_image_write.h"
#pragma GCC diagnostic pop

enum { PICTURE_SIZE = 800, WINDOW_WIDTH = 400, WINDOW_HEIGHT = 300 };
enum { HOLD_SECONDS = 1 };
enum { MARGIN = 10, LOGO_MARGIN = 20 };

static GLFWwindow* window;
static wb_texture_t* texture;
static wb_rect_t bounds; // around everywhere the sprite goes, at the scale in its file
static float file_scale;

static wb_mesh_t* logo; // with its top left corner at (0, 0)
static wb_texture_t* logo_texture;

static bool save_picture(wb_sprite_t* sprite, float time, const char* path);
static bool open_hidden(void);
static bool open_window(int width, int height, bool is_visible);
static void close_window(void);
static bool load_image(const char* path);
static bool load_logo(void);
static void find_bounds_of_everything(wb_sprite_t* sprite);
static void find_bounds(wb_sprite_t* sprite, const char* animation);
static wb_rect_t around_both(wb_rect_t a, wb_rect_t b);
static bool choose_poses(wb_sprite_t* sprite, poses_t poses);
static wb_rect_t bounds_at(wb_sprite_t* sprite, float time);
static void start_frame(wb_size_t size);
static void draw_sprite(wb_sprite_t* sprite, float time, wb_size_t size);
static void draw_logo(wb_size_t size);
static bool save_pixels(const char* path);

// ---- Save pictures ----

bool stage_save_pictures(wb_sprite_t* sprite, const char* image, poses_t poses, const char* save)
{
  if (!open_hidden())
  {
    fprintf(stderr, "Cannot start OpenGL, which draws the pictures\n");
    return false;
  }
  find_bounds_of_everything(sprite);
  bool worked = load_image(image) && choose_poses(sprite, poses);
  for (int i = 0; worked && i < poses.count; i++)
  {
    char path[MOST_PATH];
    worked = file_number(path, sizeof(path), save, i + 1, poses.count);
    if (worked)
      worked = save_picture(sprite, poses.times[i], path);
    else
      fprintf(stderr, "%s: this path is too long\n", save);
  }
  close_window();
  return worked;
}

static bool save_picture(wb_sprite_t* sprite, float time, const char* path)
{
  const wb_size_t size = {PICTURE_SIZE, PICTURE_SIZE};
  glClearColor(0, 0, 0, 0); // the background is transparent
  start_frame(size);
  // GLFW gives twice the real size on a Mac's Retina screen, even without GLFW_SCALE_FRAMEBUFFER.
  glViewport(0, 0, PICTURE_SIZE, PICTURE_SIZE);
  draw_sprite(sprite, time, size);
  return save_pixels(path);
}

// ---- Show it in a window ----

bool stage_show_window(wb_sprite_t* sprite, const char* path, const char* image, poses_t poses,
                       bool is_paused)
{
  if (!open_window(WINDOW_WIDTH, WINDOW_HEIGHT, true))
  {
    fprintf(stderr, "Cannot open a window. --save and --info do not need one.\n");
    return false;
  }
  find_bounds(sprite, poses.animation);
  if (!load_image(image) || !choose_poses(sprite, poses) || !load_logo())
  {
    close_window();
    return false;
  }
  char names[256];
  snprintf(names, sizeof(names), "%s - %s", file_name(path), file_name(image));
  glfwSetWindowTitle(window, names);

  // The library repeats an animation that loops. One that plays once holds its last pose for a
  // while here, to show how it ends, and is then played again.
  bool loops = wb_sprite_is_animation_looping(sprite, poses.animation);
  float length = wb_sprite_get_animation_length(sprite, poses.animation);
  float time = poses.times[0];
  glfwSetTime(0);
  while (!glfwWindowShouldClose(window))
  {
    double now = glfwGetTime();
    if (!is_paused) time = loops ? now : fmod(now, length + HOLD_SECONDS);
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    const wb_size_t size = {width, height};
    start_frame(size);
    draw_logo(size); // first, so that it is behind a sprite that reaches it
    draw_sprite(sprite, time, size);
    glfwSwapBuffers(window);
    glfwPollEvents();
  }
  close_window();
  return true;
}

// ---- Draw ----
//
// Sizes and places are in points, from the lower left. Some screens have more than one pixel for
// each point.

static void start_frame(wb_size_t size)
{
  int pixels_wide, pixels_high;
  glfwGetFramebufferSize(window, &pixels_wide, &pixels_high);
  glViewport(0, 0, pixels_wide, pixels_high);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(0, fmaxf(size.width, 1), 0, fmaxf(size.height, 1), -1, 1);
  glMatrixMode(GL_MODELVIEW);
  glClear(GL_COLOR_BUFFER_BIT);
}

// Only the pose changes during an animation, because the scale and place come from the bounds of
// all of it.
static void draw_sprite(wb_sprite_t* sprite, float time, wb_size_t size)
{
  float across = (size.width - 2 * MARGIN) / fmaxf(bounds.size.width, FLT_MIN);
  float up = (size.height - 2 * MARGIN) / fmaxf(bounds.size.height, FLT_MIN);
  float scale = fmaxf(fminf(across, up), 0);
  const wb_point_t lower_left = {
      (size.width - bounds.size.width * scale) / 2 - bounds.origin.x * scale,
      (size.height - bounds.size.height * scale) / 2 - bounds.origin.y * scale,
  };
  wb_sprite_set_scale(sprite, file_scale * scale);
  wb_sprite_set_time(sprite, time);
  wb_sprite_render_at_point(sprite, texture, lower_left);
}

static void draw_logo(wb_size_t size)
{
  glPushMatrix();
  glTranslatef(LOGO_MARGIN, size.height - LOGO_MARGIN, 0);
  wb_mesh_render_with_tex_id(logo, wb_texture_get_id(logo_texture));
  glPopMatrix();
}

// Surrounds the layout and every animation, so that all pictures of a sprite have one scale.
static void find_bounds_of_everything(wb_sprite_t* sprite)
{
  find_bounds(sprite, NULL);
  for (int i = 0; i < wb_sprite_animation_count(sprite); i++)
  {
    const wb_rect_t before = bounds;
    find_bounds(sprite, wb_sprite_animation_name(sprite, i));
    bounds = around_both(before, bounds);
  }
}

// Surrounds one animation from start to end, or the layout if it is NULL.
static void find_bounds(wb_sprite_t* sprite, const char* animation)
{
  wb_sprite_reset_animation_selection(sprite, animation);
  bounds = bounds_at(sprite, 0);
  float length = wb_sprite_get_animation_length(sprite, animation);
  const int moments = 100;
  for (int i = 1; i <= moments && length > 0; i++)
    bounds = around_both(bounds, bounds_at(sprite, length * i / moments));
}

static wb_rect_t around_both(wb_rect_t a, wb_rect_t b)
{
  float left = fminf(a.origin.x, b.origin.x), bottom = fminf(a.origin.y, b.origin.y);
  float right = fmaxf(a.origin.x + a.size.width, b.origin.x + b.size.width);
  float top = fmaxf(a.origin.y + a.size.height, b.origin.y + b.size.height);
  return wb_rect(left, bottom, right - left, top - bottom);
}

// Chooses the animation to draw. Returns false if there is nothing to see.
static bool choose_poses(wb_sprite_t* sprite, poses_t poses)
{
  file_scale = wb_sprite_get_scale(sprite);
  wb_sprite_reset_animation_selection(sprite, poses.animation);
  // A pose can be between the moments that find_bounds looked at.
  for (int i = 0; i < poses.count; i++)
    bounds = around_both(bounds, bounds_at(sprite, poses.times[i]));
  float longest = fmaxf(bounds.size.width, bounds.size.height);
  if (isfinite(longest) && longest > 0) return true;
  fprintf(stderr, "There is nothing to draw. Is every layer hidden, or without a size?\n");
  return false;
}

static wb_rect_t bounds_at(wb_sprite_t* sprite, float time)
{
  wb_sprite_set_time(sprite, time);
  return wb_mesh_bounds(wb_sprite_render_to_mesh(sprite));
}

static bool save_pixels(const char* path)
{
  static unsigned char pixels[PICTURE_SIZE * PICTURE_SIZE * 4];
  glReadPixels(0, 0, PICTURE_SIZE, PICTURE_SIZE, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
  // OpenGL's colours are multiplied by alpha here, and a PNG's are not.
  for (int i = 0; i < PICTURE_SIZE * PICTURE_SIZE; i++)
  {
    unsigned char* pixel = &pixels[i * 4];
    const int alpha = pixel[3];
    for (int j = 0; j < 3 && alpha > 0; j++)
    {
      int colour = (pixel[j] * 255 + alpha / 2) / alpha;
      pixel[j] = colour < 255 ? colour : 255;
    }
  }
  stbi_flip_vertically_on_write(true); // OpenGL starts from the bottom row
  if (stbi_write_png(path, PICTURE_SIZE, PICTURE_SIZE, 4, pixels, PICTURE_SIZE * 4) != 0) return true;
  fprintf(stderr, "%s: cannot write this file\n", path);
  return false;
}

// ---- Load ----

static bool load_image(const char* path)
{
  texture = wb_texture_alloc();
  return texture != NULL && wb_texture_load(texture, path); // this prints what is wrong
}

// The logo is part of the program, so this only fails if memory runs out.
static bool load_logo(void)
{
  static const unsigned char png[] = {
#embed "logo.png"
  };
  wb_image_t image = {0};
  unsigned char* pixels = stbi_load_from_memory(png, sizeof(png), &image.width, &image.height, NULL, 4);
  image.pixels = pixels;
  logo = wb_mesh_alloc();
  logo_texture = wb_texture_alloc();
  bool worked = logo != NULL && logo_texture != NULL && wb_texture_load_image(logo_texture, image);
  if (worked)
  {
    // It is drawn at half its size, to be sharp on screens with twice the pixels.
    const wb_size_t size = {image.width / 2.0f, image.height / 2.0f};
    const wb_colour_t white = {1, 1, 1, 1};
    wb_mesh_add_rect(logo, wb_rect(0, -size.height, size.width, size.height), white);
  }
  stbi_image_free(pixels);
  return worked;
}

// ---- The window ----

// Tries to do without a screen. That works with EGL, which most Linux systems have. A Mac does
// not, so there it makes a window that is never shown.
static bool open_hidden(void)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  if (open_window(PICTURE_SIZE, PICTURE_SIZE, false)) return true;
  glfwInitHint(GLFW_PLATFORM, GLFW_ANY_PLATFORM);
  glfwInitHint(GLFW_COCOA_MENUBAR, false); // stay out of the Dock
  return open_window(PICTURE_SIZE, PICTURE_SIZE, false);
}

static bool open_window(int width, int height, bool is_visible)
{
  if (!glfwInit()) return false;
  glfwWindowHint(GLFW_VISIBLE, is_visible);
  if (!is_visible)
  {
    glfwWindowHint(GLFW_CONTEXT_CREATION_API,
                   glfwGetPlatform() == GLFW_PLATFORM_NULL ? GLFW_EGL_CONTEXT_API : GLFW_NATIVE_CONTEXT_API);
    glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, false); // one pixel for each point, on any screen
  }
  // The size is only a suggestion. These names let the system recognise the window, so that it can
  // open it at the size it had last time. A Mac does that itself once it has a name.
  glfwWindowHintString(GLFW_COCOA_FRAME_NAME, is_visible ? "withbones" : "");
  glfwWindowHintString(GLFW_WAYLAND_APP_ID, "withbones");
  glfwWindowHintString(GLFW_X11_CLASS_NAME, "withbones");
  glfwWindowHintString(GLFW_X11_INSTANCE_NAME, "withbones");
  window = glfwCreateWindow(width, height, "WithBones", NULL, NULL);
  if (window == NULL)
  {
    glfwTerminate();
    return false;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  // What the library expects from OpenGL. Its colours are already multiplied by alpha.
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
  logo_texture = wb_texture_free(logo_texture);
  logo = wb_mesh_free(logo);
  glfwTerminate();
  window = NULL;
}
