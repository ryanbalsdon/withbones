// Shows one sprite. It is for checking a sprite's file, by eye or from a script.
//
// main reads the sprite and then does one of four things with it: print what is in it
// (info.c), save pictures of it, or play it in the terminal or a window (all in stage.c). It picks
// the terminal if that can show pictures.
//
// Every problem is printed on stderr, and ends the program with 1. If the command itself is
// wrong it ends with 2.

#include "file.h"
#include "info.h"
#include "stage.h"
#include "terminal.h"
#include <withbones/edit.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char help[] = {
#embed "help.txt"
    , 0};
// For AI agents, about how to make a sprite.
static const char help_skill[] = {
#embed "help_skill.md"
    , 0};

enum { MOST_SIZE = 16384 }; // what most graphics cards can draw at once

typedef struct {
  const char *sprite, *image; // paths. The image can be NULL, for the one that the sprite names
  const char* animation;      // NULL to play nothing
  const char* save;           // where to save a picture, or NULL
  float* times;               // in seconds, or NULL if none are given
  int time_count;
  float margin; // see poses_t. It is -1 if it is not given
  int size;     // see poses_t. It is 0 if it is not given
  bool info, window, help, help_skill;
} options_t;

static bool read_options(int count, char** arguments, options_t* options);
static bool check_options(const options_t* options);
static bool replaces_own_file(const options_t* options);
static bool read_times(const char* text, options_t* options);
static bool read_margin(const char* text, options_t* options);
static bool read_size(const char* text, options_t* options);
static void choose_room(const wb_sprite_t* sprite, options_t* options);
static wb_sprite_t* load_sprite(const char* path);
static bool find_image(const wb_sprite_t* sprite, options_t* options);
static bool has_animation(const wb_sprite_t* sprite, const char* name);

int main(int count, char** arguments)
{
  options_t options = {.margin = -1};
  if (!read_options(count, arguments, &options)) return 2;
  if (options.help || options.help_skill)
  {
    printf("%s", options.help_skill ? help_skill : help);
    return 0;
  }
  if (!check_options(&options)) return 2;

  wb_sprite_t* sprite = load_sprite(options.sprite);
  if (sprite == NULL) return 1;
  const float start = 0;
  bool has_times = options.times != NULL;
  choose_room(sprite, &options);
  const poses_t poses = {.animation = options.animation,
                         .times = has_times ? options.times : &start,
                         .count = has_times ? options.time_count : 1,
                         .margin = options.margin,
                         .size = options.size};
  bool worked = poses.animation == NULL || has_animation(sprite, poses.animation);
  if (worked && !options.info) worked = find_image(sprite, &options);
  if (worked && options.info)
    info_print(sprite, options.sprite, poses.animation, poses.times[0]);
  else if (worked && options.save != NULL)
    worked = stage_save_pictures(sprite, options.image, poses, options.save);
  else if (worked && !options.window && terminal_open())
    worked = stage_show_in_terminal(sprite, options.image, poses, has_times || poses.animation == NULL);
  else if (worked)
    worked = stage_show_window(sprite, options.sprite, options.image, poses, has_times);
  wb_sprite_free(sprite);
  free(options.times);
  return worked ? 0 : 1;
}

// ---- The command ----

static bool read_options(int count, char** arguments, options_t* options)
{
  for (int i = 1; i < count; i++)
  {
    const char *argument = arguments[i], *value = arguments[i + 1]; // NULL after the last one
    if (strcmp(argument, "--info") == 0)
      options->info = true;
    else if (strcmp(argument, "--window") == 0)
      options->window = true;
    else if (strcmp(argument, "--help") == 0 || strcmp(argument, "-h") == 0)
      options->help = true;
    else if (strcmp(argument, "--help-skill") == 0)
      options->help_skill = true;
    else if (strcmp(argument, "--animation") == 0 || strcmp(argument, "--time") == 0 ||
             strcmp(argument, "--margin") == 0 || strcmp(argument, "--save") == 0 ||
             strcmp(argument, "--size") == 0)
    {
      if (value == NULL)
      {
        fprintf(stderr, "%s needs something after it. See --help.\n", argument);
        return false;
      }
      if (strcmp(argument, "--animation") == 0) options->animation = value;
      if (strcmp(argument, "--save") == 0) options->save = value;
      if (strcmp(argument, "--time") == 0 && !read_times(value, options)) return false;
      if (strcmp(argument, "--margin") == 0 && !read_margin(value, options)) return false;
      if (strcmp(argument, "--size") == 0 && !read_size(value, options)) return false;
      i++;
    }
    else if (argument[0] == '-')
    {
      fprintf(stderr, "There is no option %s. See --help.\n", argument);
      return false;
    }
    else if (options->sprite == NULL)
      options->sprite = argument;
    else if (options->image == NULL)
      options->image = argument;
    else
    {
      fprintf(stderr, "%s is one file too many. Give a sprite and its image.\n", argument);
      return false;
    }
  }
  return true;
}

static bool check_options(const options_t* options)
{
  const char* problem = NULL;
  if (options->sprite == NULL)
    problem = "Give the sprite's JSON file.";
  else if (options->info + options->window + (options->save != NULL) > 1)
    problem = "Use only one of --info, --window and --save.";
  else if (options->times != NULL && options->animation == NULL)
    problem = "--time needs an --animation. Nothing moves without one.";
  else if (options->time_count > 1 && options->save == NULL)
    problem = "Several times need --save. Nothing else shows more than one.";
  else if (options->size > 0 && (options->window || options->info))
    problem = "--size is for a picture. A window can be resized by hand.";
  if (problem == NULL) return true;
  fprintf(stderr, "%s See --help.\n", problem);
  return false;
}

// Whether a picture would be saved over the sprite or its image.
static bool replaces_own_file(const options_t* options)
{
  int count = options->time_count > 0 ? options->time_count : 1;
  for (int i = 0; i < count; i++)
  {
    char path[MOST_PATH];
    if (!file_number(path, sizeof(path), options->save, i + 1, count)) continue; // it is not saved
    if (file_is_same(path, options->sprite) || file_is_same(path, options->image)) return true;
  }
  return false;
}

// Reads one number, or several with commas between them.
static bool read_times(const char* text, options_t* options)
{
  int count = 1;
  for (const char* letter = text; *letter != '\0'; letter++)
  {
    if (*letter == ',') count++;
  }
  free(options->times); // from an earlier --time
  options->times = malloc(count * sizeof(float));
  options->time_count = count;
  if (options->times == NULL) return false;

  const char* next = text;
  for (int i = 0; i < count; i++)
  {
    char* end;
    float time = strtof(next, &end);
    const char expected = i < count - 1 ? ',' : '\0';
    if (end == next || *end != expected || !isfinite(time) || time < 0)
    {
      fprintf(stderr, "--time should be seconds from 0, such as 0.5 or 0,0.5,1, not \"%s\".\n", text);
      return false;
    }
    options->times[i] = time;
    next = end + 1;
  }
  return true;
}

static bool read_margin(const char* text, options_t* options)
{
  char* end;
  options->margin = strtof(text, &end);
  if (end != text && *end == '\0' && isfinite(options->margin) && options->margin >= 0) return true;
  fprintf(stderr, "--margin should be a number from 0, such as 0.35 or 2, not \"%s\".\n", text);
  return false;
}

static bool read_size(const char* text, options_t* options)
{
  char* end;
  long size = strtol(text, &end, 10);
  if (end == text || *end != '\0' || size < 1 || size > MOST_SIZE)
  {
    fprintf(stderr, "--size should be a whole number of pixels from 1 to %d, such as 1440, not \"%s\".\n",
            MOST_SIZE, text);
    return false;
  }
  options->size = size;
  return true;
}

// Chooses the margin and size that were not given. A frame already says how much room there should be, so it
// gets no margin, and a saved picture has a pixel for each of the frame's.
static void choose_room(const wb_sprite_t* sprite, options_t* options)
{
  const wb_size_t frame = wb_sprite_get_frame_size(sprite);
  const bool has_frame = frame.width > 0, saves = options->save != NULL;
  // Saved pictures have more room, because they are for checking that nothing goes wrong far outside.
  if (options->margin < 0) options->margin = has_frame ? 0 : saves ? 0.35f : 0.15f;
  if (options->size > 0) return;
  options->size = saves ? 800 : 600;
  if (!has_frame || !saves) return;
  const float longest = fmaxf(frame.width, frame.height) * (1 + 2 * options->margin);
  options->size = fmaxf(fminf(roundf(longest), MOST_SIZE), 1);
}

// ---- The sprite ----

static wb_sprite_t* load_sprite(const char* path)
{
  char* text = file_read(path);
  if (text == NULL)
  {
    fprintf(stderr, "%s: cannot read this file\n", path);
    return NULL;
  }
  wb_sprite_t* sprite = wb_sprite_alloc();
  if (sprite != NULL && wb_sprite_load(sprite, text) == NULL)
  {
    fprintf(stderr, "%s: %s\n", path, wb_sprite_get_load_error(sprite));
    sprite = wb_sprite_free(sprite);
  }
  free(text);
  return sprite;
}

// Uses the image that the sprite names, unless the command has another. Then nothing may be saved over
// either file.
static bool find_image(const wb_sprite_t* sprite, options_t* options)
{
  static char path[MOST_PATH];
  const char* file = wb_sprite_get_image_file(sprite);
  if (options->image == NULL && file == NULL)
  {
    fprintf(stderr, "%s: its \"image\" has no \"file\", so give an image after it\n", options->sprite);
    return false;
  }
  if (options->image == NULL)
  {
    if (!file_beside(path, sizeof(path), options->sprite, file))
    {
      fprintf(stderr, "%s: the path of its image is too long\n", options->sprite);
      return false;
    }
    options->image = path;
  }
  if (options->save == NULL || !replaces_own_file(options)) return true;
  fprintf(stderr, "--save would replace one of the sprite's own files\n");
  return false;
}

static bool has_animation(const wb_sprite_t* sprite, const char* name)
{
  int count = wb_sprite_animation_count(sprite);
  for (int i = 0; i < count; i++)
  {
    if (strcmp(wb_sprite_animation_name(sprite, i), name) == 0) return true;
  }
  fprintf(stderr, "There is no animation \"%s\". ", name);
  if (count == 0) fprintf(stderr, "This sprite has none.");
  for (int i = 0; i < count; i++)
    fprintf(stderr, "%s\"%s\"", i == 0 ? "This sprite has " : ", ", wb_sprite_animation_name(sprite, i));
  fprintf(stderr, "\n");
  return false;
}
