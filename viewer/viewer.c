// Shows one sprite. It is for checking a sprite's file, by eye or from a script.
//
// main reads the sprite and then does one of three things with it: print what is in it
// (info.c), save a picture of it, or play it in a window (both in stage.c).
//
// Every problem is printed on stderr, and ends the program with 1. If the command itself is
// wrong it ends with 2.

#include "file.h"
#include "info.h"
#include "stage.h"
#include <withbones/edit.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char help[] =
    "Checks, shows and takes pictures of a WithBones sprite.\n"
    "\n"
    "  viewer SPRITE.json --info                 check the file and list what is in it\n"
    "  viewer SPRITE.json IMAGE --save OUT.png   save a picture, without opening a window\n"
    "  viewer SPRITE.json IMAGE                  show it in a window\n"
    "\n"
    "Options for a picture or a window:\n"
    "  --animation NAME   play this animation. Without it, the sprite rests in its layout\n"
    "  --time SECONDS     stop at this time in the animation. A picture starts at 0\n"
    "\n"
    "The sprite is always made to fit, and does not change size during an animation.\n"
    "Ends with 0 if everything worked, 1 if a file has a problem and 2 if the command does.\n";

typedef struct {
  const char *sprite, *image; // paths
  const char* animation;      // NULL to play nothing
  const char* save;           // where to save a picture, or NULL
  bool has_time;
  float time;
  bool info, help;
} options_t;

static bool read_options(int count, char** arguments, options_t* options);
static bool check_options(const options_t* options);
static bool read_time(const char* text, float* time);
static wb_sprite_t* load_sprite(const char* path);
static bool has_animation(const wb_sprite_t* sprite, const char* name);

int main(int count, char** arguments)
{
  options_t options = {0};
  if (!read_options(count, arguments, &options)) return 2;
  if (options.help)
  {
    printf("%s", help);
    return 0;
  }
  if (!check_options(&options)) return 2;

  wb_sprite_t* sprite = load_sprite(options.sprite);
  if (sprite == NULL) return 1;
  const pose_t pose = {.animation = options.animation, .time = options.time};
  bool worked = pose.animation == NULL || has_animation(sprite, pose.animation);
  if (worked && options.info)
    info_print(sprite, options.sprite);
  else if (worked && options.save != NULL)
    worked = stage_save_picture(sprite, options.image, pose, options.save);
  else if (worked)
    worked = stage_show_window(sprite, options.sprite, options.image, pose, options.has_time);
  wb_sprite_free(sprite);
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
    else if (strcmp(argument, "--help") == 0 || strcmp(argument, "-h") == 0)
      options->help = true;
    else if (strcmp(argument, "--animation") == 0 || strcmp(argument, "--time") == 0 ||
             strcmp(argument, "--save") == 0)
    {
      if (value == NULL)
      {
        fprintf(stderr, "%s needs something after it. See --help.\n", argument);
        return false;
      }
      if (strcmp(argument, "--animation") == 0) options->animation = value;
      if (strcmp(argument, "--save") == 0) options->save = value;
      if (strcmp(argument, "--time") == 0)
      {
        options->has_time = true;
        if (!read_time(value, &options->time)) return false;
      }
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
  else if (options->info && options->save != NULL)
    problem = "Use either --info or --save, not both.";
  else if (!options->info && options->image == NULL)
    problem = "Give the sprite's image after its JSON file, or use --info to only check the JSON.";
  else if (options->has_time && options->animation == NULL)
    problem = "--time needs an --animation. Nothing moves without one.";
  else if (options->save != NULL &&
           (strcmp(options->save, options->sprite) == 0 || strcmp(options->save, options->image) == 0))
    problem = "--save would replace one of the sprite's own files.";
  if (problem == NULL) return true;
  fprintf(stderr, "%s See --help.\n", problem);
  return false;
}

static bool read_time(const char* text, float* time)
{
  char* end;
  *time = strtof(text, &end);
  if (end != text && *end == '\0' && isfinite(*time) && *time >= 0) return true;
  fprintf(stderr, "--time should be a number of seconds from 0, not \"%s\".\n", text);
  return false;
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
