#ifndef WITHBONES_FileTools_h
#define WITHBONES_FileTools_h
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



#include "ObjCTypes.h"

typedef struct {
	char* filename;
    char* data;
    char** linedata;
    int lines;
} ftTextFile;


int ftTestForExtension(const char* filename, const char* extension);
void ftGetFilePath(const char* filename, char* fileWithPath);
void ftSetApplPath(const char* path);


//WARNING: This function WILL malloc data as textFile->data. Call free() on that pointer before releasing the struct!
int ftLoadTextFile(const char* filename, ftTextFile* textFile);


//some handy string function
int atob(const char* string);

#endif