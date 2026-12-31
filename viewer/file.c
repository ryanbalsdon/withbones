// See file.h.

#include "file.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

char* file_read(const char* path)
{
  FILE* file = fopen(path, "rb");
  if (file == NULL) return NULL;
  char* contents = NULL;
  size_t length = 0, size = 0;
  while (!feof(file) && !ferror(file))
  {
    size = size > 0 ? size * 2 : 64 << 10;
    char* larger = realloc(contents, size);
    if (larger == NULL) break;
    contents = larger;
    length += fread(contents + length, 1, size - length - 1, file);
  }
  bool worked = feof(file) && !ferror(file);
  fclose(file);
  if (worked)
  {
    contents[length] = '\0';
    return contents;
  }
  free(contents);
  return NULL;
}

const char* file_name(const char* path)
{
  const char* slash = strrchr(path, '/');
  return slash != NULL ? slash + 1 : path;
}

bool file_beside(char* found, size_t size, const char* path, const char* reference)
{
  int folder = reference[0] == '/' ? 0 : file_name(path) - path;
  return snprintf(found, size, "%.*s%s", folder, path, reference) < (int)size;
}

bool file_is_same(const char* a, const char* b)
{
  struct stat first, second;
  if (stat(a, &first) != 0 || stat(b, &second) != 0) return false;
  return first.st_dev == second.st_dev && first.st_ino == second.st_ino;
}

file_version_t file_get_version(const char* path)
{
  struct stat now;
  if (stat(path, &now) != 0) return (file_version_t){0};
#ifdef __APPLE__
  const struct timespec changed = now.st_mtimespec;
#else
  const struct timespec changed = now.st_mtim;
#endif
  return (file_version_t){.exists = true,
                          .device = now.st_dev,
                          .number = now.st_ino,
                          .size = now.st_size,
                          .seconds = changed.tv_sec,
                          .nanoseconds = changed.tv_nsec};
}

bool file_is_same_version(file_version_t a, file_version_t b)
{
  if (!a.exists || !b.exists) return a.exists == b.exists;
  if (a.device != b.device || a.number != b.number) return false;
  return a.size == b.size && a.seconds == b.seconds && a.nanoseconds == b.nanoseconds;
}

bool file_number(char* numbered, size_t size, const char* path, int number, int count)
{
  if (count == 1) return snprintf(numbered, size, "%s", path) < (int)size;
  // The number goes before the ending, if the file has one.
  const char* name = file_name(path);
  const char* ending = strrchr(name, '.');
  if (ending == NULL || ending == name) ending = path + strlen(path);
  // Every number has as many digits as the last, so that the files sort in order.
  int digits = snprintf(NULL, 0, "%d", count);
  int length = snprintf(numbered, size, "%.*s-%0*d%s", (int)(ending - path), path, digits, number, ending);
  return length < (int)size;
}
