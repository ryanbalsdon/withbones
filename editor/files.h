#ifndef EDITOR_FILES_H
#define EDITOR_FILES_H

// Reads and writes files, and lists folders. On a web page there is no disk, so opening asks
// the browser for a file and saving offers one to download.

#include <stdbool.h>
#include <stddef.h>

enum { PATH_SIZE = 1024 };

typedef struct {
  char name[256];
  bool is_folder;
} file_entry_t;

// Ends with a zero. Free it. Returns NULL if it cannot be read.
char* file_read(const char* path);
// Writes beside the file first, so that a failure never leaves half of one. On a web page
// it also starts a download.
bool file_write(const char* path, const char* text);
bool file_exists(const char* path);

// Folders first and then by name. Leaves out hidden files, and any file without one of these
// endings, such as ".png.jpg". Returns how many it found, and free the list.
int file_list(const char* folder, const char* endings, file_entry_t** entries);
void file_full_path(const char* path, char full[PATH_SIZE]);

// The part of a path after the last slash.
const char* file_name(const char* path);
// Everything before it, or "." if there is no slash.
void file_folder(const char* path, char folder[PATH_SIZE]);
void file_join(const char* folder, const char* name, char path[PATH_SIZE]);
// How to get to a file from a folder, such as ../art/hero.png. On a web page it is only the name,
// because files are downloaded side by side.
void file_relative(const char* path, const char* folder, char relative[PATH_SIZE]);
bool file_ends_with(const char* path, const char* ending);

// On a web page, asks for files. They arrive through file_take_arrival, and any that are
// dropped on the page do too.
void file_ask(void);
// On a web page, opens the licenses of what is inside it in another tab.
void file_show_licenses(void);
// On a web page, opens the project's page on GitHub in another tab.
void file_show_project(void);
// Returns whether a file has arrived since the last call.
bool file_take_arrival(char path[PATH_SIZE]);
void file_add_arrival(const char* path);

#endif
