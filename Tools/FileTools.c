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
#include "FileTools.h"
#if TARGET_OS_MAC || TARGET_OS_IPHONE
#include "objc/objc.h"
#include "objc/runtime.h"
#include "objc/message.h"
#include "CoreFoundation/CFBase.h"
#include "CoreFoundation/CFString.h"
#endif
#include <stdlib.h>



int ftTestForExtension(const char* filename, const char* extension) {
    const char* fileExtension = strrchr(filename, '.');
    if (!fileExtension || !extension) {
        printf("File has no extension: %s\n", filename);
        return NO;
    }
    else fileExtension++;
    
    if (strcmp(fileExtension, extension) == 0)
        return YES;
    return NO;
}

static char* applPath;
void ftSetApplPath(const char* path) {
	if (path == nil) return;
	if (applPath != nil) free(applPath);
	applPath = (char*)malloc(strlen(path) + 1);
	strcpy(applPath, path);

	printf("Set default resource path to: %s\n", applPath);
}


void ftGetFilePath(const char* filename, char* fileWithPath) {
    if (fileWithPath == 0) {
        printf("fileWithPath unallocated in ftGetFilePath\n");
        return;
    }
    
    char path[512];
	path[0] = 0;
    
#if TARGET_OS_MAC || TARGET_OS_IPHONE
    
    Class NSBundle = objc_lookUpClass("NSBundle");
    id obj_mainBundle = objc_msgSend((id)NSBundle, sel_getUid("mainBundle"));

    CFStringRef cfFilename = CFStringCreateWithCString(nil, filename, kCFStringEncodingUTF8);
    
    id (*objc_msgSend_pathForResource)(id self, SEL _cmd, id name, id ext) = (void*)objc_msgSend;
    id obj_path = objc_msgSend_pathForResource(obj_mainBundle, sel_getUid("pathForResource:ofType:"), (id)cfFilename, 0);
    
    CFRelease(cfFilename);
    
    if (obj_path == nil) {
        printf("Failed to find file: %s\n", filename);
        return;
    }
    CFStringGetCString((CFStringRef)obj_path, path, 512, kCFStringEncodingUTF8);
    
#elif defined(__linux__)
    if (applPath && filename[0] != '/')
        snprintf(path, sizeof(path), "%s/resources/%s", applPath, filename);
    else
        snprintf(path, sizeof(path), "%s", filename);
#else
	if (applPath == 0) {
		printf("applPath not allocated. File Search disabled.\n");
		return;
	}
	sprintf(path, "%sresources\\%s", applPath, filename);
	//printf("Found file at: %s\n", path);
#endif
    
    strcpy(fileWithPath, path);

    
}




int ftLoadTextFile(const char* filename, ftTextFile* textFile) {
    //WithBones_SpriteDesignData* data = malloc(sizeof(WithBones_SpriteDesignData));
    textFile->filename = (char*)malloc((strlen(filename)+1) * sizeof(char));
    strcpy(textFile->filename, filename);
    
    //char path[512];
    //ftGetFilePath(filename, path);
    FILE* file = fopen(filename, "rb");
    if (file == 0) {
        printf("Can't open file: %s\n", filename);
        return NO;
    }
    
    fseek(file, 0L, SEEK_END);
    int fileSize = ftell(file);
    fseek(file, 0L, SEEK_SET);
    
    textFile->data = (char*)malloc((fileSize+1)*sizeof(char));
	int readCount = fread(textFile->data, 1, fileSize, file);
    if (readCount != fileSize) {
        printf("File Read Error: %s\n", filename);
        return NO;
    }
    
    //first counting lines
    int lines = 0;
    for (int i=0; i<fileSize; i++)
        if (textFile->data[i] == '\n')
            lines++;
    if (lines <= 0)
        return NO;
    
    textFile->lines = lines;
    textFile->linedata = (char**)malloc(lines*sizeof(char*));
    textFile->linedata[0] = textFile->data;
    int currentLine = 0;
    for (int i=0; i<fileSize-1; i++) {
        if (textFile->data[i] == '\n') {
            currentLine++;
            textFile->data[i] = 0;
            textFile->linedata[currentLine] = &textFile->data[i+1];
        }
        else if (textFile->data[i] == '\r')
            textFile->data[i] = 0;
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




