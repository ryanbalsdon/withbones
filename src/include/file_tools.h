// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_FILE_TOOLS_H
#define WB_FILE_TOOLS_H
#include <withbones/types.h>

bool wb_file_test_for_extension(const char* filename, const char* extension);
void wb_file_get_path(const char* filename, char* file_with_path);
void wb_file_set_app_path(const char* path);

#endif
