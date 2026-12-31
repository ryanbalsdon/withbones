// See watch.h.
//
// watch_files runs on the thread. It looks at both files several times a second, and loads one once it has
// stopped changing, because a program may still be writing it. What it loads waits in "next" until
// everything that belongs together is there. Then it goes to "ready", where watch_take finds it.
//
// Only "ready" and "has_context" are used by both threads, and only while their lock is held.

#include "watch.h"
#include "load.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum { LOOKS_PER_SECOND = 10 };

typedef struct {
  char path[MOST_PATH];
  file_version_t loaded; // or tried, if it did not work
  file_version_t seen;   // at the last look
} watched_t;

static pthread_t thread;
static bool is_running;
static atomic_bool should_stop;
static GLFWwindow* context;

static watched_t sprite_file, image_file;
static bool is_image_chosen; // by the command, so the one that the sprite names does not matter
static bool is_new_path;     // the sprite names another image, which has not been tried
static bool has_image;       // some version of the image at this path has been loaded
static changes_t next;

static changes_t ready;
static bool has_context;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t got_context = PTHREAD_COND_INITIALIZER;

static void* watch_files(void* nothing);
static void load_next_sprite(void);
static void load_next_image(void);
static void hand_over(void);
static bool has_changed(watched_t* file);
static void free_changes(changes_t* changes);

// ---- For the thread that draws ----

bool watch_start(files_t files, GLFWwindow* own_context)
{
  snprintf(sprite_file.path, MOST_PATH, "%s", files.sprite);
  snprintf(image_file.path, MOST_PATH, "%s", files.image);
  sprite_file.loaded = sprite_file.seen = files.sprite_version;
  image_file.loaded = image_file.seen = files.image_version;
  is_image_chosen = files.is_image_chosen;
  is_new_path = false;
  has_image = true;
  context = own_context;
  should_stop = false;
  has_context = false;
  is_running = pthread_create(&thread, NULL, watch_files, NULL) == 0;
  if (!is_running) return false;
  // Getting the context can keep OpenGL busy for longer than a frame, so do not start to draw before that.
  pthread_mutex_lock(&lock);
  while (!has_context)
    pthread_cond_wait(&got_context, &lock);
  pthread_mutex_unlock(&lock);
  return true;
}

changes_t watch_take(void)
{
  pthread_mutex_lock(&lock);
  const changes_t changes = ready;
  ready = (changes_t){0};
  pthread_mutex_unlock(&lock);
  return changes;
}

void watch_stop(void)
{
  if (!is_running) return;
  should_stop = true;
  pthread_join(thread, NULL);
  is_running = false;
}

// ---- The thread ----

static void* watch_files(void* nothing)
{
  glfwMakeContextCurrent(context); // to load textures
  pthread_mutex_lock(&lock);
  has_context = true;
  pthread_cond_signal(&got_context);
  pthread_mutex_unlock(&lock);
  while (!should_stop)
  {
    if (has_changed(&sprite_file)) load_next_sprite();
    if (is_new_path || has_changed(&image_file)) load_next_image();
    if (has_image) hand_over();
    nanosleep(&(struct timespec){.tv_nsec = 1000000000 / LOOKS_PER_SECOND}, NULL);
  }
  free_changes(&next);
  free_changes(&ready);
  glfwMakeContextCurrent(NULL);
  return nothing;
}

static void load_next_sprite(void)
{
  wb_sprite_t* sprite = load_sprite(sprite_file.path);
  if (sprite == NULL) return;
  char path[MOST_PATH];
  wb_rect_t bounds;
  bool worked = is_image_chosen || load_find_image(path, sizeof(path), sprite, sprite_file.path);
  if (!worked || !load_find_bounds(sprite, &bounds))
  {
    wb_sprite_free(sprite);
    return;
  }
  wb_sprite_free(next.sprite);
  next.sprite = sprite;
  if (is_image_chosen || strcmp(path, image_file.path) == 0) return;
  next.texture = wb_texture_free(next.texture); // the other image's
  snprintf(image_file.path, MOST_PATH, "%s", path);
  is_new_path = true;
  has_image = false;
}

static void load_next_image(void)
{
  if (is_new_path) image_file.loaded = image_file.seen = file_get_version(image_file.path);
  is_new_path = false;
  wb_texture_t* texture = wb_texture_alloc();
  if (texture == NULL || !wb_texture_load(texture, image_file.path)) // this prints what is wrong
  {
    wb_texture_free(texture);
    return;
  }
  glFinish(); // so that the other thread does not have to wait for the graphics card
  wb_texture_free(next.texture);
  next.texture = texture;
  has_image = true;
}

static void hand_over(void)
{
  if (next.sprite == NULL && next.texture == NULL) return;
  pthread_mutex_lock(&lock);
  const changes_t old = ready;
  if (next.sprite != NULL) ready.sprite = next.sprite;
  if (next.texture != NULL) ready.texture = next.texture;
  pthread_mutex_unlock(&lock);
  // Whatever was not taken in time.
  if (next.sprite != NULL) wb_sprite_free(old.sprite);
  if (next.texture != NULL) wb_texture_free(old.texture);
  next = (changes_t){0};
}

// Whether there is a version to load that is not still being written. Then it counts as loaded, so that one
// with a problem is only tried once. A missing file has not changed, because programs often replace a file
// by removing it first.
static bool has_changed(watched_t* file)
{
  const file_version_t now = file_get_version(file->path);
  const bool has_settled = file_is_same_version(now, file->seen);
  file->seen = now;
  if (!now.exists || !has_settled || file_is_same_version(now, file->loaded)) return false;
  file->loaded = now;
  return true;
}

static void free_changes(changes_t* changes)
{
  wb_sprite_free(changes->sprite);
  wb_texture_free(changes->texture);
  *changes = (changes_t){0};
}
