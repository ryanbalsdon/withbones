#ifndef FILE_H
#define FILE_H

#include <stdbool.h>
#include <stddef.h>

enum { MOST_PATH = 4096 }; // enough for the longest path on Linux and a Mac

// Returns everything in a file with a zero after it, for the caller to free. NULL if it
// cannot be read.
char* file_read(const char* path);

// The path without its folders.
const char* file_name(const char* path);

// Writes the path of something that a file refers to, which starts from that file's own folder.
// Returns false if there is no room for it.
bool file_beside(char* found, size_t size, const char* path, const char* reference);

// Whether both exist and are one file, however their paths are written.
bool file_is_same(const char* a, const char* b);

// Tells whether a file has changed since an earlier look. All zeros if there is no file.
typedef struct {
  bool exists;
  long long device, number; // these change when another file takes its place
  long long size, seconds, nanoseconds;
} file_version_t;

file_version_t file_get_version(const char* path);
bool file_is_same_version(file_version_t a, file_version_t b);

// What a sprite is loaded from.
typedef struct {
  const char *sprite, *image;                   // paths
  bool is_image_chosen;                         // instead of the one that the sprite names
  file_version_t sprite_version, image_version; // the ones that were loaded
} files_t;

// Writes the path of one numbered file out of several, such as pose-07.png for the 7th of 12
// pose.png. A file on its own keeps its path. Returns false if there is no room for it.
bool file_number(char* numbered, size_t size, const char* path, int number, int count);

#endif
