#ifndef FILE_H
#define FILE_H

// Returns everything in a file with a zero after it, for the caller to free. NULL if it
// cannot be read.
char* file_read(const char* path);

// The path without its folders.
const char* file_name(const char* path);

#endif
