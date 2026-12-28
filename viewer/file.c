// See file.h.

#include "file.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
