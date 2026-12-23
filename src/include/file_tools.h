#ifndef WB_FILE_TOOLS_H
#define WB_FILE_TOOLS_H
/*
 *    Copyright 2012 Ryan Balsdon
 *
 *    This file is part of the WithBones libraries.
 *
 *    WithBones is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation, either version 3 of the License, or
 *    (at your option) any later version.
 *
 *    WithBones is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with WithBones.  If not, see <http://www.gnu.org/licenses/>.
 */



#include <withbones/types.h>

typedef struct {
	char* filename;
    char* data;
    char** linedata;
    int lines;
} wb_text_file_t;


int wb_file_test_for_extension(const char* filename, const char* extension);
void wb_file_get_path(const char* filename, char* file_with_path);
void wb_file_set_app_path(const char* path);


//WARNING: This function WILL malloc data as text_file->data. Call free() on that pointer before releasing the struct!
int wb_file_load_text(const char* filename, wb_text_file_t* text_file);


//some handy string function
int atob(const char* string);

#endif