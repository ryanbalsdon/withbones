// How the document is kept
//
// History is a list of whole sprites, saved as text. That is about 50 KB for samples/bonecurl.json, so
// hundreds of steps cost less than one photograph, and undoing cannot miss anything.
// project_finish_frame adds a step when something changed and the mouse has let go.
//
// Each step also remembers what was selected, so undoing shows you what it undid.

#include "project.h"
#include <GLFW/glfw3.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "assets.h"
#include "keys.h"
#include "tidy.h"

enum { MOST_STEPS = 400, STEP_NAME_SIZE = 96 };

typedef struct {
  char* text;
  char name[STEP_NAME_SIZE]; // what changed since the step before
  char layer[WB_NAME_SIZE], animation[WB_NAME_SIZE];
  editor_mode_t mode;
  float time;
  bool is_picture_named;
  wb_point_t shift;
} step_t;

project_t project;

static step_t steps[MOST_STEPS];
static int step_count, current_step;
static char* saved_text;
static bool has_changed;
static char change_name[STEP_NAME_SIZE];
static char message[320];
static double message_time;

static void start_history(void);
static void set_step_text(const char* text);
static void add_step(char* text);
static void go_to(int step, const step_t* view);
static char* to_text(void);
static bool open_text(const char* text, const char* name);
static bool load_text(const char* text);
static void load_step(int step);
static bool load_picture(const char* path);
static bool find_named_picture(char path[PATH_SIZE]);
static void measure_in_picture(void);
static bool has_cut_layers(void);
static void forget_picture(void);
static void find_picture_for(const char* path);
static void name_picture_from(const char* path);
static void choose_first_animation(void);
static bool is_animation(const char* name);

bool project_start(void)
{
  project.sprite = wb_sprite_alloc();
  project.texture = wb_texture_alloc();
  if (project.sprite == NULL || project.texture == NULL) return false;
  project_new();
  return true;
}

bool project_has_picture(void)
{
  return wb_texture_get_image(project.texture).pixels != NULL;
}

// ---- Places ----

float project_picture_height(void)
{
  if (!project_has_picture()) return 1;
  wb_image_t image = wb_texture_get_image(project.texture);
  return (float)image.height / image.width;
}

float project_pixels(void)
{
  return wb_sprite_get_image_size(project.sprite).width;
}

wb_point_t project_place_to_pixels(wb_point_t place)
{
  return wb_point(place.x * project_pixels(), (project_picture_height() - place.y) * project_pixels());
}

wb_point_t project_place_from_pixels(wb_point_t pixels)
{
  return wb_point(pixels.x / project_pixels(), project_picture_height() - pixels.y / project_pixels());
}

wb_point_t project_distance_to_pixels(wb_point_t distance)
{
  return wb_point(distance.x * project_pixels(), -distance.y * project_pixels());
}

wb_point_t project_distance_from_pixels(wb_point_t pixels)
{
  return wb_point(pixels.x / project_pixels(), -pixels.y / project_pixels());
}

// ---- Files ----

void project_new(void)
{
  wb_sprite_free(project.sprite);
  wb_texture_free(project.texture);
  project = (project_t){.sprite = wb_sprite_alloc(),
                        .texture = wb_texture_alloc(),
                        .file_scale = 1,
                        .layer = WB_NO_LAYER,
                        .shows_ghosts = project.shows_ghosts};
  wb_sprite_set_scale(project.sprite, 1);
  wb_sprite_set_image_size(project.sprite, wb_size(100, 100)); // until there is a picture to measure
  message[0] = '\0';
  start_history();
}

bool project_open(const char* path)
{
  char* text = file_read(path);
  if (text == NULL)
  {
    project_say("Cannot read %s", file_name(path));
    return false;
  }
  bool worked = open_text(text, file_name(path));
  free(text);
  if (!worked) return false;
  snprintf(project.path, PATH_SIZE, "%s", path);
  find_picture_for(path);
  start_history();
  return true;
}

void project_open_example(void)
{
  if (!open_text(asset_example.bytes, "The skeleton")) return;
  project.path[0] = '\0';
  project.picture_path[0] = '\0';
  wb_image_t image;
  unsigned char* pixels = asset_read_picture(&asset_example_picture, &image);
  if (pixels == NULL || !wb_texture_load_image(project.texture, image))
    project_say("There is not enough memory for the picture");
  free(pixels);
  start_history();
}

// Shows a sprite from the beginning. The name is for saying what is wrong with it.
static bool open_text(const char* text, const char* name)
{
  bool had_layers = wb_sprite_layer_count(project.sprite) > 0;
  if (!load_text(text))
  {
    project_say("%s: %s", name, wb_sprite_get_load_error(project.sprite));
    return false;
  }
  if (had_layers) forget_picture();
  project.layer = WB_NO_LAYER;
  project.time = 0;
  project.is_playing = false;
  project.is_picture_named = false;
  project.shift = wb_point(0, 0);
  project.animation[0] = '\0';
  choose_first_animation();
  project.mode = project.animation[0] != '\0' ? MODE_ANIMATE : MODE_LAYOUT;
  project.tool = project.mode == MODE_ANIMATE ? WB_KEYFRAME_TYPE_ROTATION : WB_KEYFRAME_TYPE_TRANSLATION;
  message[0] = '\0'; // it was about the sprite before
  return true;
}

bool project_open_picture(const char* path)
{
  if (!load_picture(path)) return false;
  project.is_picture_named = false;
  message[0] = '\0'; // it could have been asking for this

  bool is_empty = wb_sprite_layer_count(project.sprite) == 0;
  if (is_empty) project.mode = MODE_CUT;
  measure_in_picture();
  bool is_untouched = is_empty && step_count == 1 && !has_changed;
  if (is_untouched) start_history(); // so that there is nothing to undo or save yet
  if (!is_untouched && !has_cut_layers()) project_changed("Open a picture");
  return true;
}

static bool load_picture(const char* path)
{
  wb_texture_t* texture = wb_texture_alloc();
  if (texture == NULL) return false;
  if (!wb_texture_load(texture, path))
  {
    wb_texture_free(texture);
    return false;
  }
  wb_texture_free(project.texture);
  project.texture = texture;
  snprintf(project.picture_path, PATH_SIZE, "%s", path);
  return true;
}

void project_get_picture_name(char name[PATH_SIZE])
{
  const char* named = wb_sprite_get_image_file(project.sprite);
  if (project.is_picture_named || project.picture_path[0] == '\0')
  {
    snprintf(name, PATH_SIZE, "%s", named != NULL ? named : "");
    return;
  }
  // Until the sprite has a folder, the best guess is that it will be beside its picture.
  char folder[PATH_SIZE];
  file_folder(project.path[0] != '\0' ? project.path : project.picture_path, folder);
  file_relative(project.picture_path, folder, name);
}

void project_name_picture(const char* name)
{
  if (!wb_sprite_set_image_file(project.sprite, name))
  {
    project_say("That name is too long");
    return;
  }
  project.is_picture_named = true;
  char path[PATH_SIZE];
  if (find_named_picture(path))
  {
    if (!load_picture(path)) project_say("%s is not a picture", file_name(path));
    measure_in_picture();
  }
  else if (name[0] != '\0' && project.path[0] != '\0')
    project_say("There is no %s yet, so this still shows the old picture", name);
  project_changed("Name the picture");
}

// Until something is cut from it, a sprite measures in the pixels of its picture. After that the numbers
// in its file stay as they are, so that the same picture can be used at any size.
static void measure_in_picture(void)
{
  if (!project_has_picture() || has_cut_layers()) return;
  wb_image_t image = wb_texture_get_image(project.texture);
  wb_sprite_set_image_size(project.sprite, wb_size(image.width, image.height));
}

static bool has_cut_layers(void)
{
  for (int i = 0; i < wb_sprite_layer_count(project.sprite); i++)
    if (!project_is_bone(i)) return true;
  return false;
}

bool project_save(const char* path)
{
  name_picture_from(path);
  char* text = to_text();
  char* tidy = text != NULL ? tidy_json(text) : NULL;
  bool worked = tidy != NULL && file_write(path, tidy);
  free(tidy);
  if (!worked)
  {
    free(text);
    return false;
  }
  free(saved_text);
  saved_text = text;
  if (!has_changed) set_step_text(text);
  if (path != project.path) snprintf(project.path, PATH_SIZE, "%s", path);
  return true;
}

bool project_has_unsaved_changes(void)
{
  return has_changed || saved_text == NULL || strcmp(steps[current_step].text, saved_text) != 0;
}

// It belonged to the sprite before.
static void forget_picture(void)
{
  wb_texture_free(project.texture);
  project.texture = wb_texture_alloc();
  project.picture_path[0] = '\0';
}

// Writes how to get to the open picture from the sprite's file into the sprite.
static void name_picture_from(const char* path)
{
  if (project.picture_path[0] == '\0' || project.is_picture_named) return;
  char folder[PATH_SIZE], relative[PATH_SIZE];
  file_folder(path, folder);
  file_relative(project.picture_path, folder, relative);
  wb_sprite_set_image_file(project.sprite, relative);
}

// Opens the one that the sprite names. If that is not there, it opens the one in the same folder
// whose name starts most like the sprite's.
static void find_picture_for(const char* path)
{
  char folder[PATH_SIZE], best_path[PATH_SIZE] = "";
  file_folder(path, folder);
  if (find_named_picture(best_path) && project_open_picture(best_path)) return;
  best_path[0] = '\0';
  const char* name = file_name(path);
  int stem = strcspn(name, "."), best = 2;
  file_entry_t* entries;
  int count = file_list(folder, ".png.jpg.jpeg", &entries);
  for (int i = 0; i < count; i++)
  {
    if (entries[i].is_folder) continue;
    int same = 0;
    while (same < stem && strncasecmp(name, entries[i].name, same + 1) == 0)
      same++;
    if (same <= best) continue;
    best = same;
    file_join(folder, entries[i].name, best_path);
  }
  free(entries);
  if (best_path[0] != '\0' && project_open_picture(best_path)) return;
  // One that was opened first must be for these pieces.
  if (!project_has_picture()) project_say("Now open the picture that %s was cut from", name);
}

// Finds the picture that the sprite names. Returns false if it is not there.
static bool find_named_picture(char path[PATH_SIZE])
{
  const char* name = wb_sprite_get_image_file(project.sprite);
  if (name == NULL || (name[0] != '/' && project.path[0] == '\0')) return false;
  char folder[PATH_SIZE];
  file_folder(project.path, folder);
  if (name[0] == '/') snprintf(path, PATH_SIZE, "%s", name);
  if (name[0] != '/') file_join(folder, name, path);
  return file_exists(path);
}

// ---- Changes ----

void project_shift(wb_point_t distance)
{
  for (int i = 0; i < wb_sprite_layer_count(project.sprite); i++)
  {
    wb_layer_t* layer = wb_sprite_layer_at(project.sprite, i);
    if (wb_layer_get_parent(layer) != WB_NO_LAYER) continue;
    wb_layout_t layout = wb_layer_get_layout(layer);
    layout.position.x += distance.x;
    layout.position.y += distance.y;
    wb_layer_set_layout(layer, layout);
  }
  project.shift.x += distance.x;
  project.shift.y += distance.y;
}

void project_changed(const char* format, ...)
{
  va_list words;
  va_start(words, format);
  vsnprintf(change_name, sizeof(change_name), format, words);
  va_end(words);
  has_changed = true;
}

void project_finish_frame(bool is_mouse_held)
{
  if (!has_changed || is_mouse_held) return;
  has_changed = false;
  char* text = to_text();
  if (text == NULL)
  {
    project_say("That could not be kept for undoing. Is a name or number not valid?");
    return;
  }
  if (strcmp(text, steps[current_step].text) == 0)
  {
    free(text);
    return;
  }
  add_step(text);
}

const char* project_undo_name(void)
{
  return current_step > 0 ? steps[current_step].name : NULL;
}

const char* project_redo_name(void)
{
  return current_step + 1 < step_count ? steps[current_step + 1].name : NULL;
}

void project_restart_change(void)
{
  if (!has_changed) return;
  load_step(current_step);
  has_changed = false;
}

void project_undo(void)
{
  if (current_step == 0) return;
  project_say("Undid: %s", steps[current_step].name);
  go_to(current_step - 1, &steps[current_step]);
}

void project_redo(void)
{
  if (current_step + 1 == step_count) return;
  project_say("Redid: %s", steps[current_step + 1].name);
  go_to(current_step + 1, &steps[current_step + 1]);
}

static void go_to(int step, const step_t* view)
{
  const char* named = wb_sprite_get_image_file(project.sprite);
  char old_name[PATH_SIZE], path[PATH_SIZE];
  snprintf(old_name, PATH_SIZE, "%s", named != NULL ? named : "");
  load_step(step);
  named = wb_sprite_get_image_file(project.sprite);
  // Naming a picture opened it, so that has to be undone too.
  if (named != NULL && strcmp(named, old_name) != 0 && find_named_picture(path)) load_picture(path);
  measure_in_picture(); // that step may be from before the picture was opened
  current_step = step;
  has_changed = false;
  project.is_playing = false;
  project.mode = view->mode;
  project.time = view->time;
  snprintf(project.animation, WB_NAME_SIZE, "%s", view->animation);
  if (!is_animation(project.animation)) choose_first_animation();
  keys_forget_selection();
  project_select(wb_sprite_find_layer(project.sprite, view->layer));
}

static void load_step(int step)
{
  if (!load_text(steps[step].text)) return;
  project.is_picture_named = steps[step].is_picture_named;
  project.shift = steps[step].shift;
}

static void start_history(void)
{
  for (int i = 0; i < step_count; i++)
    free(steps[i].text);
  step_count = current_step = 0;
  has_changed = false;
  keys_forget_selection();
  add_step(to_text());
  free(saved_text);
  saved_text = to_text();
}

// Saving can change which picture the sprite names. That is not a step to undo.
static void set_step_text(const char* text)
{
  char* copy = strdup(text);
  if (copy == NULL) return;
  free(steps[current_step].text);
  steps[current_step].text = copy;
}

// Anything that was undone is lost.
static void add_step(char* text)
{
  while (step_count > current_step + 1)
    free(steps[--step_count].text);
  if (step_count == MOST_STEPS)
  {
    free(steps[0].text);
    memmove(&steps[0], &steps[1], (MOST_STEPS - 1) * sizeof(steps[0]));
    step_count--;
  }
  step_t* step = &steps[step_count];
  *step = (step_t){.text = text,
                   .mode = project.mode,
                   .time = project.time,
                   .is_picture_named = project.is_picture_named,
                   .shift = project.shift};
  snprintf(step->name, sizeof(step->name), "%s", change_name);
  snprintf(step->layer, sizeof(step->layer), "%s", project_layer_name(project.layer));
  snprintf(step->animation, sizeof(step->animation), "%s", project.animation);
  current_step = step_count++;
}

// Free it. Returns NULL if something in the sprite cannot be saved.
static char* to_text(void)
{
  wb_sprite_set_scale(project.sprite, project.file_scale);
  char* text = NULL;
  size_t length = 0;
  for (size_t size = 64 << 10; length == 0 && size <= 64 << 20; size *= 4)
  {
    free(text);
    text = malloc(size);
    if (text == NULL) break;
    length = wb_sprite_save(project.sprite, text, size);
  }
  wb_sprite_set_scale(project.sprite, 1);
  if (length > 0)
  {
    char* smaller = realloc(text, length + 1);
    return smaller != NULL ? smaller : text;
  }
  free(text);
  return NULL;
}

static bool load_text(const char* text)
{
  if (wb_sprite_load(project.sprite, text) == NULL) return false;
  project.file_scale = wb_sprite_get_scale(project.sprite);
  wb_sprite_set_scale(project.sprite, 1);
  return true;
}

// ---- Selection ----

void project_select(int layer)
{
  if (layer >= wb_sprite_layer_count(project.sprite)) layer = WB_NO_LAYER;
  project.layer = layer;
}

void project_select_named(const char* name)
{
  project_select(wb_sprite_find_layer(project.sprite, name));
}

const char* project_layer_name(int layer)
{
  if (layer < 0 || layer >= wb_sprite_layer_count(project.sprite)) return "";
  return wb_layer_get_name(wb_sprite_layer_at(project.sprite, layer));
}

bool project_is_bone(int layer)
{
  return layer != WB_NO_LAYER && !wb_layer_has_picture(wb_sprite_layer_at(project.sprite, layer));
}

void project_set_mode(editor_mode_t mode)
{
  if (mode == project.mode) return;
  project.mode = mode;
  project.is_playing = false;
  keys_forget_selection();
  if (mode == MODE_ANIMATE && !is_animation(project.animation)) choose_first_animation();
  if (mode == MODE_ANIMATE) project.tool = WB_KEYFRAME_TYPE_ROTATION;
  if (mode == MODE_LAYOUT) project.tool = WB_KEYFRAME_TYPE_TRANSLATION;
}

void project_select_animation(const char* name)
{
  if (strcmp(project.animation, name) == 0) return;
  snprintf(project.animation, WB_NAME_SIZE, "%s", name);
  project.time = 0;
  keys_forget_selection();
}

void project_number_name(const char* name, int number, char numbered[WB_NAME_SIZE])
{
  int length = strlen(name), end = length;
  while (end > 0 && name[end - 1] >= '0' && name[end - 1] <= '9')
    end--;
  bool has_number = end < length && end > 1 && name[end - 1] == ' ';
  if (has_number) length = end - 1;
  if (length > WB_NAME_SIZE - 7) length = WB_NAME_SIZE - 7;
  // Do not cut a letter in half.
  while (length > 0 && (name[length] & 0xC0) == 0x80)
    length--;
  snprintf(numbered, WB_NAME_SIZE, "%.*s %d", length, name, number);
}

static void choose_first_animation(void)
{
  project.animation[0] = '\0';
  if (wb_sprite_animation_count(project.sprite) > 0)
    snprintf(project.animation, WB_NAME_SIZE, "%s", wb_sprite_animation_name(project.sprite, 0));
}

static bool is_animation(const char* name)
{
  for (int i = 0; i < wb_sprite_animation_count(project.sprite); i++)
    if (strcmp(wb_sprite_animation_name(project.sprite, i), name) == 0) return true;
  return false;
}

// ---- Play ----

void project_play_or_pause(void)
{
  project.is_playing = !project.is_playing;
  float length = wb_sprite_get_animation_length(project.sprite, project.animation);
  if (project.is_playing && project.time >= length) project.time = 0;
}

// ---- Messages ----

void project_say(const char* format, ...)
{
  va_list words;
  va_start(words, format);
  vsnprintf(message, sizeof(message), format, words);
  va_end(words);
  message_time = glfwGetTime();
}

const char* project_message(float* age)
{
  *age = glfwGetTime() - message_time;
  return message[0] != '\0' && *age < 5 ? message : NULL;
}
