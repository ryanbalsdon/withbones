// See stage.h.
//
// They all draw the same way, with draw_sprite. It puts the sprite's frame in the middle, or its layout if it
// has no frame, with room around it for animations to move in. In a window it does so again for every frame,
// because the size can change.

#include "stage.h"
#include "file.h"
#include "terminal.h"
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

enum { WINDOW_WIDTH = 400, WINDOW_HEIGHT = 300 };
enum { HOLD_SECONDS = 1 };
static const float window_color[] = {0.11f, 0.14f, 0.16f};
enum { LOGO_MARGIN = 20 };

// In whole pixels.
typedef struct {
  int width, height;
} picture_size_t;

static GLFWwindow* window;
static wb_texture_t* texture;
static wb_rect_t bounds; // the sprite's frame, or around its layout, at the scale in its file
static float file_scale;
static float margin; // see poses_t

static wb_mesh_t* logo; // with its top left corner at (0, 0)
static wb_texture_t* logo_texture;

static bool save_picture(wb_sprite_t* sprite, float time, picture_size_t size, const char* path);
static void report_cut_off(wb_sprite_t* sprite, const char* path);
static float find_needed_margin(const wb_sprite_t* sprite, int layer);
static bool send_picture(wb_sprite_t* sprite, float time, picture_size_t size);
static picture_size_t find_picture_size(const wb_sprite_t* sprite, poses_t poses);
static picture_size_t find_window_size(const wb_sprite_t* sprite, poses_t poses);
static wb_size_t add_margin(wb_size_t size, float sizes);
static unsigned char* draw_picture(wb_sprite_t* sprite, float time, picture_size_t size);
static float find_time(wb_sprite_t* sprite, const char* animation);
static bool open_hidden(picture_size_t size);
static bool open_window(picture_size_t size, bool is_visible);
static void close_window(void);
static bool load_image(const char* path);
static bool load_logo(void);
static bool find_bounds(wb_sprite_t* sprite);
static bool has_frame(const wb_sprite_t* sprite);
static void start_frame(wb_size_t size);
static void draw_sprite(wb_sprite_t* sprite, float time, wb_size_t size);
static void draw_logo(wb_size_t size, float scale, float space);
static unsigned char* read_pixels(picture_size_t size);

// ---- Save pictures ----

bool stage_save_pictures(wb_sprite_t* sprite, const char* image, poses_t poses, const char* save)
{
  const picture_size_t size = find_picture_size(sprite, poses);
  if (!open_hidden(size))
  {
    fprintf(stderr, "Cannot start OpenGL to draw %d by %d pixels\n", size.width, size.height);
    return false;
  }
  margin = poses.margin;
  bool worked = load_image(image) && find_bounds(sprite);
  wb_sprite_reset_animation_selection(sprite, poses.animation);
  for (int i = 0; worked && i < poses.count; i++)
  {
    char path[MOST_PATH];
    worked = file_number(path, sizeof(path), save, i + 1, poses.count);
    if (worked)
      worked = save_picture(sprite, poses.times[i], size, path);
    else
      fprintf(stderr, "%s: this path is too long\n", save);
    if (worked) report_cut_off(sprite, path);
  }
  close_window();
  return worked;
}

static bool save_picture(wb_sprite_t* sprite, float time, picture_size_t size, const char* path)
{
  glClearColor(0, 0, 0, 0); // the background is transparent
  unsigned char* pixels = draw_picture(sprite, time, size);
  if (pixels == NULL) return false;
  bool worked = stbi_write_png(path, size.width, size.height, 4, pixels, size.width * 4) != 0;
  if (!worked) fprintf(stderr, "%s: cannot write this file\n", path);
  free(pixels);
  return worked;
}

// Says which layers the last picture had no room for, so that nobody mistakes it for a bad pose. It goes by
// their corners, so a layer with an empty edge can be named when nothing that shows is missing.
static void report_cut_off(wb_sprite_t* sprite, const char* path)
{
  wb_sprite_set_scale(sprite, file_scale); // the scale of the bounds
  wb_sprite_render_to_mesh(sprite);        // the same pose again
  const float rounding = 0.001f;
  float needed = margin + rounding;
  int count = 0, furthest = WB_NO_LAYER;
  for (int i = 0; i < wb_sprite_layer_count(sprite); i++)
  {
    const wb_layer_t* layer = wb_sprite_layer_at(sprite, i);
    if (wb_layer_is_hidden(layer) || !wb_layer_has_picture(layer)) continue;
    if (wb_layer_get_movement(layer, WB_KEYFRAME_TYPE_ALPHA).x <= 0) continue;
    const float own = find_needed_margin(sprite, i);
    if (own > margin + rounding) count++;
    if (own <= needed) continue;
    needed = own;
    furthest = i;
  }
  if (count == 0) return;
  fprintf(stderr, "%s: \"%s\"", path, wb_layer_get_name(wb_sprite_layer_at(sprite, furthest)));
  if (count > 1) fprintf(stderr, " and %d other layer%s", count - 1, count == 2 ? "" : "s");
  fprintf(stderr, " %s outside the picture. --margin %.2f has room for %s\n",
          count == 1 ? "reaches" : "reach", ceilf(needed * 100) / 100, count == 1 ? "it" : "them");
}

// The smallest margin that a picture needs to have the whole layer in it.
static float find_needed_margin(const wb_sprite_t* sprite, int layer)
{
  const float longest = fmaxf(bounds.size.width, bounds.size.height);
  const wb_point_t middle = {bounds.origin.x + bounds.size.width / 2,
                             bounds.origin.y + bounds.size.height / 2};
  wb_point_t corners[4];
  wb_sprite_get_outline(sprite, layer, corners);
  // Without a frame the picture is square.
  const float half_width = (has_frame(sprite) ? bounds.size.width : longest) / 2;
  const float half_height = (has_frame(sprite) ? bounds.size.height : longest) / 2;
  float outside = -INFINITY;
  for (int i = 0; i < 4; i++)
  {
    outside = fmaxf(outside, fabsf(corners[i].x - middle.x) - half_width);
    outside = fmaxf(outside, fabsf(corners[i].y - middle.y) - half_height);
  }
  return outside / longest;
}

// ---- Show it in the terminal ----

bool stage_show_in_terminal(wb_sprite_t* sprite, const char* image, poses_t poses, bool is_paused)
{
  margin = poses.margin;
  const picture_size_t size = find_picture_size(sprite, poses);
  bool worked = open_hidden(size);
  if (!worked) fprintf(stderr, "Cannot start OpenGL to draw %d by %d pixels\n", size.width, size.height);
  worked = worked && load_image(image) && find_bounds(sprite) && load_logo();
  wb_sprite_reset_animation_selection(sprite, poses.animation);
  glfwSetTime(0);
  if (worked && is_paused) worked = send_picture(sprite, poses.times[0], size);
  while (worked && !is_paused && !terminal_has_key())
  {
    worked = send_picture(sprite, find_time(sprite, poses.animation), size);
    terminal_wait();
  }
  terminal_close();
  close_window();
  return worked;
}

static bool send_picture(wb_sprite_t* sprite, float time, picture_size_t size)
{
  glClearColor(window_color[0], window_color[1], window_color[2], 1);
  unsigned char* pixels = draw_picture(sprite, time, size);
  if (pixels == NULL) return false;
  bool worked = terminal_show(pixels, size.width, size.height);
  if (!worked) fprintf(stderr, "The terminal did not take the picture\n");
  free(pixels);
  return worked;
}

// ---- Show it in a window ----

bool stage_show_window(wb_sprite_t* sprite, const char* path, const char* image, poses_t poses,
                       bool is_paused)
{
  if (!open_window(find_window_size(sprite, poses), true))
  {
    fprintf(stderr, "Cannot open a window. --save and --info do not need one.\n");
    return false;
  }
  margin = poses.margin;
  if (!load_image(image) || !find_bounds(sprite) || !load_logo())
  {
    close_window();
    return false;
  }
  wb_sprite_reset_animation_selection(sprite, poses.animation);
  char names[256];
  snprintf(names, sizeof(names), "%s - %s", file_name(path), file_name(image));
  glfwSetWindowTitle(window, names);

  glfwSetTime(0);
  while (!glfwWindowShouldClose(window))
  {
    const float time = is_paused ? poses.times[0] : find_time(sprite, poses.animation);
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    const wb_size_t size = {width, height};
    start_frame(size);
    draw_logo(size, 1, LOGO_MARGIN);
    draw_sprite(sprite, time, size); // after the logo, so that it is in front where they meet
    glfwSwapBuffers(window);
    glfwPollEvents();
  }
  close_window();
  return true;
}

// Where a playing animation is now. The library repeats one that loops. One that plays once holds its last
// pose for a while here, to show how it ends, and is then played again.
static float find_time(wb_sprite_t* sprite, const char* animation)
{
  const double now = glfwGetTime();
  if (wb_sprite_is_animation_looping(sprite, animation)) return now;
  return fmod(now, wb_sprite_get_animation_length(sprite, animation) + HOLD_SECONDS);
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

// It has the shape of the frame with its margin, or is square without a frame.
static picture_size_t find_picture_size(const wb_sprite_t* sprite, poses_t poses)
{
  if (!has_frame(sprite)) return (picture_size_t){poses.size, poses.size};
  const wb_size_t shown = add_margin(wb_sprite_get_frame_size(sprite), poses.margin);
  const float scale = poses.size / fmaxf(shown.width, shown.height);
  return (picture_size_t){fmaxf(roundf(shown.width * scale), 1), fmaxf(roundf(shown.height * scale), 1)};
}

// As large as the frame with its margin, unless that would fill the screen.
static picture_size_t find_window_size(const wb_sprite_t* sprite, poses_t poses)
{
  if (!has_frame(sprite)) return (picture_size_t){WINDOW_WIDTH, WINDOW_HEIGHT};
  const wb_size_t shown = add_margin(wb_sprite_get_frame_size(sprite), poses.margin);
  int screen_width = 1280, screen_height = 800; // if there is no way to know
  GLFWmonitor* monitor = glfwInit() ? glfwGetPrimaryMonitor() : NULL;
  if (monitor != NULL) glfwGetMonitorWorkarea(monitor, NULL, NULL, &screen_width, &screen_height);
  const float most = 0.8f;
  const float scale = fminf(fminf(most * screen_width / shown.width, most * screen_height / shown.height), 1);
  return (picture_size_t){fmaxf(roundf(shown.width * scale), 1), fmaxf(roundf(shown.height * scale), 1)};
}

static wb_size_t add_margin(wb_size_t size, float sizes)
{
  const float room = 2 * sizes * fmaxf(size.width, size.height);
  return wb_size(size.width + room, size.height + room);
}

// Only the pose changes during an animation, because the scale and place come from the frame or the layout.
static void draw_sprite(wb_sprite_t* sprite, float time, wb_size_t size)
{
  const float room = 2 * margin * fmaxf(bounds.size.width, bounds.size.height);
  float across = size.width / fmaxf(bounds.size.width + room, FLT_MIN);
  float up = size.height / fmaxf(bounds.size.height + room, FLT_MIN);
  float scale = fmaxf(fminf(across, up), 0);
  const wb_point_t lower_left = {
      (size.width - bounds.size.width * scale) / 2 - bounds.origin.x * scale,
      (size.height - bounds.size.height * scale) / 2 - bounds.origin.y * scale,
  };
  wb_sprite_set_scale(sprite, file_scale * scale);
  wb_sprite_set_time(sprite, time);
  wb_sprite_render_at_point(sprite, texture, lower_left);
}

// Draws it over OpenGL's clear color, and the logo if that is loaded, and returns the pixels, with the bottom
// row first. Free them afterwards.
static unsigned char* draw_picture(wb_sprite_t* sprite, float time, picture_size_t size)
{
  const wb_size_t points = {size.width, size.height};
  start_frame(points);
  // GLFW gives twice the real size on a Mac's Retina screen, even without GLFW_SCALE_FRAMEBUFFER.
  glViewport(0, 0, size.width, size.height);
  // It covers the same part of the picture at any size.
  const float shortest = fminf(points.width, points.height);
  if (logo != NULL) draw_logo(points, shortest / 430, shortest / 40);
  draw_sprite(sprite, time, points);
  return read_pixels(size);
}

// Leaves some space above it and to its left.
static void draw_logo(wb_size_t size, float scale, float space)
{
  glPushMatrix();
  glTranslatef(space, size.height - space, 0);
  glScalef(scale, scale, 1);
  wb_mesh_render_with_tex_id(logo, wb_texture_get_id(logo_texture));
  glPopMatrix();
}

// Uses the frame. Without one, it surrounds every layer that is not hidden, where the layout puts it. That
// includes the ones that are invisible until an animation shows them. Returns false if there is nothing to
// see.
static bool find_bounds(wb_sprite_t* sprite)
{
  file_scale = wb_sprite_get_scale(sprite);
  wb_sprite_reset_animation_selection(sprite, NULL);
  wb_sprite_render_to_mesh(sprite); // puts the layers in their places
  float left = INFINITY, bottom = INFINITY, right = -INFINITY, top = -INFINITY;
  for (int i = 0; i < wb_sprite_layer_count(sprite); i++)
  {
    const wb_layer_t* layer = wb_sprite_layer_at(sprite, i);
    if (wb_layer_is_hidden(layer) || !wb_layer_has_picture(layer)) continue;
    wb_point_t corners[4];
    wb_sprite_get_outline(sprite, i, corners);
    for (int j = 0; j < 4; j++)
    {
      left = fminf(left, corners[j].x);
      right = fmaxf(right, corners[j].x);
      bottom = fminf(bottom, corners[j].y);
      top = fmaxf(top, corners[j].y);
    }
  }
  bounds = wb_rect(left, bottom, right - left, top - bottom);
  float longest = fmaxf(bounds.size.width, bounds.size.height);
  if (!isfinite(longest) || longest <= 0)
  {
    fprintf(stderr, "There is nothing to draw. Is every layer hidden, or without a size?\n");
    return false;
  }
  if (!has_frame(sprite)) return true;
  // It hangs from the upper left corner of the image, which is 1 wide at a scale of 1.
  const wb_size_t image = wb_sprite_get_image_size(sprite), frame = wb_sprite_get_frame_size(sprite);
  const float pixel = file_scale / image.width;
  bounds = wb_rect(0, (image.height - frame.height) * pixel, frame.width * pixel, frame.height * pixel);
  return true;
}

static bool has_frame(const wb_sprite_t* sprite)
{
  return wb_sprite_get_frame_size(sprite).width > 0;
}

static unsigned char* read_pixels(picture_size_t size)
{
  const size_t count = (size_t)size.width * size.height;
  unsigned char* pixels = malloc(count * 4);
  if (pixels == NULL)
  {
    fprintf(stderr, "There is not enough memory for a picture of %d by %d pixels\n", size.width, size.height);
    return NULL;
  }
  glReadPixels(0, 0, size.width, size.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
  // OpenGL's colours are multiplied by alpha here, and a PNG's are not.
  for (size_t i = 0; i < count; i++)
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
  return pixels;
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
static bool open_hidden(picture_size_t size)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  if (open_window(size, false)) return true;
  glfwInitHint(GLFW_PLATFORM, GLFW_ANY_PLATFORM);
  glfwInitHint(GLFW_COCOA_MENUBAR, false); // stay out of the Dock
  return open_window(size, false);
}

static bool open_window(picture_size_t size, bool is_visible)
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
  window = glfwCreateWindow(size.width, size.height, "WithBones", NULL, NULL);
  if (window == NULL)
  {
    glfwTerminate();
    return false;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  // What the library expects from OpenGL. Its colours are already multiplied by alpha.
  glClearColor(window_color[0], window_color[1], window_color[2], 1);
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
