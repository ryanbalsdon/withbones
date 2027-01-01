// See files.h. The parts that differ on a web page are together at the end.

#include "files.h"
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

enum { MOST_ARRIVALS = 16 };

static char arrivals[MOST_ARRIVALS][PATH_SIZE];
static int arrival_count;

static int compare_entries(const void* a, const void* b);
static bool has_any_ending(const char* name, const char* endings);
static void offer_download(const char* path);

// ---- Read and write ----

char* file_read(const char* path)
{
  FILE* file = fopen(path, "rb");
  if (file == NULL) return NULL;
  fseek(file, 0, SEEK_END);
  long size = ftell(file);
  rewind(file);
  char* contents = size >= 0 ? calloc(1, size + 1) : NULL;
  if (contents != NULL && fread(contents, 1, size, file) != (size_t)size)
  {
    free(contents);
    contents = NULL;
  }
  fclose(file);
  return contents;
}

bool file_write(const char* path, const char* text)
{
  char draft[PATH_SIZE + 8];
  snprintf(draft, sizeof(draft), "%s.new", path);
  FILE* file = fopen(draft, "wb");
  if (file == NULL) return false;
  bool worked = fputs(text, file) >= 0;
  worked = fclose(file) == 0 && worked;
  worked = worked && rename(draft, path) == 0;
  if (!worked) remove(draft);
  if (worked) offer_download(path);
  return worked;
}

bool file_exists(const char* path)
{
  struct stat info;
  return stat(path, &info) == 0;
}

// ---- Folders ----

int file_list(const char* folder, const char* endings, file_entry_t** entries)
{
  *entries = NULL;
  DIR* directory = opendir(folder);
  if (directory == NULL) return 0;
  int count = 0, room = 0;
  struct dirent* found;
  while ((found = readdir(directory)) != NULL)
  {
    if (found->d_name[0] == '.' || strlen(found->d_name) >= sizeof((*entries)->name)) continue;
    char path[PATH_SIZE];
    struct stat info;
    file_join(folder, found->d_name, path);
    if (stat(path, &info) != 0) continue;
    bool is_folder = S_ISDIR(info.st_mode);
    if (!is_folder && !has_any_ending(found->d_name, endings)) continue;
    if (count == room)
    {
      room = room > 0 ? room * 2 : 64;
      file_entry_t* larger = realloc(*entries, room * sizeof(**entries));
      if (larger == NULL) break;
      *entries = larger;
    }
    file_entry_t* entry = &(*entries)[count++];
    strcpy(entry->name, found->d_name);
    entry->is_folder = is_folder;
  }
  closedir(directory);
  if (count > 0) qsort(*entries, count, sizeof(**entries), compare_entries);
  return count;
}

void file_full_path(const char* path, char full[PATH_SIZE])
{
  char* found = realpath(path, NULL);
  snprintf(full, PATH_SIZE, "%s", found != NULL ? found : path);
  free(found);
}

static int compare_entries(const void* a, const void* b)
{
  const file_entry_t *first = a, *second = b;
  if (first->is_folder != second->is_folder) return first->is_folder ? -1 : 1;
  return strcasecmp(first->name, second->name);
}

static bool has_any_ending(const char* name, const char* endings)
{
  while (*endings != '\0')
  {
    char ending[16];
    size_t length = 1 + strcspn(endings + 1, ".");
    snprintf(ending, sizeof(ending), "%.*s", (int)length, endings);
    if (file_ends_with(name, ending)) return true;
    endings += length;
  }
  return false;
}

// ---- Paths ----

const char* file_name(const char* path)
{
  const char* slash = strrchr(path, '/');
  return slash != NULL ? slash + 1 : path;
}

void file_folder(const char* path, char folder[PATH_SIZE])
{
  const char* slash = strrchr(path, '/');
  if (slash == NULL) snprintf(folder, PATH_SIZE, ".");
  if (slash == path) snprintf(folder, PATH_SIZE, "/");
  if (slash != NULL && slash != path) snprintf(folder, PATH_SIZE, "%.*s", (int)(slash - path), path);
}

void file_join(const char* folder, const char* name, char path[PATH_SIZE])
{
  bool has_slash = folder[0] != '\0' && folder[strlen(folder) - 1] == '/';
  snprintf(path, PATH_SIZE, "%s%s%s", folder, has_slash ? "" : "/", name);
}

void file_relative(const char* path, const char* folder, char relative[PATH_SIZE])
{
#ifdef __EMSCRIPTEN__
  (void)folder;
  snprintf(relative, PATH_SIZE, "%s", file_name(path));
#else
  char to[PATH_SIZE], from[PATH_SIZE];
  file_full_path(path, to);
  file_full_path(folder, from);
  strncat(from, "/", sizeof(from) - strlen(from) - 1);
  // Leave out the folders that both are in, and go up from the others.
  int shared = 0;
  for (int i = 0; to[i] != '\0' && to[i] == from[i]; i++)
  {
    if (to[i] == '/') shared = i + 1;
  }
  relative[0] = '\0';
  for (const char* next = from + shared; *next != '\0'; next++)
  {
    if (*next == '/') strncat(relative, "../", PATH_SIZE - strlen(relative) - 1);
  }
  strncat(relative, to + shared, PATH_SIZE - strlen(relative) - 1);
#endif
}

bool file_ends_with(const char* path, const char* ending)
{
  size_t length = strlen(path), ending_length = strlen(ending);
  return length >= ending_length && strcasecmp(path + length - ending_length, ending) == 0;
}

// ---- Arrivals ----

void file_add_arrival(const char* path)
{
  if (arrival_count == MOST_ARRIVALS) return;
  snprintf(arrivals[arrival_count++], PATH_SIZE, "%s", path);
}

bool file_take_arrival(char path[PATH_SIZE])
{
  if (arrival_count == 0) return false;
  strcpy(path, arrivals[0]);
  arrival_count--;
  memmove(arrivals[0], arrivals[1], arrival_count * sizeof(arrivals[0]));
  return true;
}

// ---- On a web page ----

#ifdef __EMSCRIPTEN__

// The page calls this once it has put a file where C can read it.
EMSCRIPTEN_KEEPALIVE void editor_file_arrived(const char* path)
{
  file_add_arrival(path);
}

void file_ask(void)
{
  EM_ASM({ Module.askForFiles(); });
}

void file_show_licenses(void)
{
  EM_ASM({ window.open('licenses.txt', '_blank', 'noopener'); });
}

void file_show_project(void)
{
  EM_ASM({ window.open('https://github.com/ryanbalsdon/withbones', '_blank', 'noopener'); });
}

static void offer_download(const char* path)
{
  EM_ASM({ Module.offerFile(UTF8ToString($0)); }, path);
}

#else

void file_ask(void)
{
}

void file_show_licenses(void)
{
}

void file_show_project(void)
{
}

static void offer_download(const char* path)
{
  (void)path;
}

#endif
