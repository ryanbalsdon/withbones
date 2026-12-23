//
//  FileTools.c
//  WithBones
//
//  Created by Ryan Balsdon on 12-10-20.
//
//

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#include <stdio.h>
#include <string.h>
#include "file_tools.h"
#if TARGET_OS_MAC || TARGET_OS_IPHONE
#include <CoreFoundation/CoreFoundation.h>
#include <unistd.h>
#endif
#include <stdlib.h>



int wb_file_test_for_extension(const char* filename, const char* extension) {
    const char* file_extension = strrchr(filename, '.');
    if (!file_extension || !extension) {
        printf("File has no extension: %s\n", filename);
        return NO;
    }
    else file_extension++;
    
    if (strcmp(file_extension, extension) == 0)
        return YES;
    return NO;
}

static char* app_path;
void wb_file_set_app_path(const char* path) {
	if (path == nil) return;
	if (app_path != nil) free(app_path);
	app_path = (char*)malloc(strlen(path) + 1);
	strcpy(app_path, path);

	printf("Set default resource path to: %s\n", app_path);
}


void wb_file_get_path(const char* filename, char* file_with_path) {
    if (file_with_path == 0) {
        printf("file_with_path unallocated in wb_file_get_path\n");
        return;
    }
    file_with_path[0] = 0;
    
    char path[512];
	path[0] = 0;
    
#if TARGET_OS_MAC || TARGET_OS_IPHONE
    
    // Use the path as given if it exists, otherwise look inside the app bundle.
    if (access(filename, R_OK) == 0) {
        snprintf(path, sizeof(path), "%s", filename);
    } else {
        CFStringRef name = CFStringCreateWithCString(NULL, filename, kCFStringEncodingUTF8);
        CFBundleRef bundle = CFBundleGetMainBundle();
        CFURLRef url = name && bundle ? CFBundleCopyResourceURL(bundle, name, NULL, NULL) : NULL;
        if (name) CFRelease(name);
        if (!url) {
            printf("Failed to find file: %s\n", filename);
            return;
        }
        CFURLGetFileSystemRepresentation(url, true, (UInt8*)path, sizeof(path));
        CFRelease(url);
    }

#elif defined(__linux__)
    if (app_path && filename[0] != '/')
        snprintf(path, sizeof(path), "%s/resources/%s", app_path, filename);
    else
        snprintf(path, sizeof(path), "%s", filename);
#else
	if (app_path == 0) {
		printf("applPath not allocated. File Search disabled.\n");
		return;
	}
	sprintf(path, "%sresources\\%s", app_path, filename);
	//printf("Found file at: %s\n", path);
#endif
    
    strcpy(file_with_path, path);

    
}




int wb_file_load_text(const char* filename, wb_text_file_t* text_file) {
    text_file->filename = (char*)malloc((strlen(filename)+1) * sizeof(char));
    strcpy(text_file->filename, filename);
    
    //char path[512];
    //wb_file_get_path(filename, path);
    FILE* file = fopen(filename, "rb");
    if (file == 0) {
        printf("Can't open file: %s\n", filename);
        return NO;
    }
    
    fseek(file, 0L, SEEK_END);
    int file_size = ftell(file);
    fseek(file, 0L, SEEK_SET);
    
    text_file->data = (char*)malloc((file_size+1)*sizeof(char));
	int read_count = fread(text_file->data, 1, file_size, file);
    if (read_count != file_size) {
        printf("File Read Error: %s\n", filename);
        return NO;
    }
    
    //first counting lines
    int lines = 0;
    for (int i=0; i<file_size; i++)
        if (text_file->data[i] == '\n')
            lines++;
    if (lines <= 0)
        return NO;
    
    text_file->lines = lines;
    text_file->linedata = (char**)malloc(lines*sizeof(char*));
    text_file->linedata[0] = text_file->data;
    int current_line = 0;
    for (int i=0; i<file_size-1; i++) {
        if (text_file->data[i] == '\n') {
            current_line++;
            text_file->data[i] = 0;
            text_file->linedata[current_line] = &text_file->data[i+1];
        }
        else if (text_file->data[i] == '\r')
            text_file->data[i] = 0;
    }
    
    return YES;
    
    
    
}



int atob(const char* string) {
    if (strcmp(string, "true"))
        return YES;
    else if (strcmp(string, "false"))
        return NO;
    else if (strcmp(string, "True"))
        return YES;
    else if (strcmp(string, "False"))
        return NO;
    
    printf("Error parsing string for bool: %s\n", string);
    return NO;
}




