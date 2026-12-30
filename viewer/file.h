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

// Writes the path of one numbered file out of several, such as pose-07.png for the 7th of 12
// pose.png. A file on its own keeps its path. Returns false if there is no room for it.
bool file_number(char* numbered, size_t size, const char* path, int number, int count);

#endif
