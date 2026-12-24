//
//  file_tools.c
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

bool wb_file_test_for_extension(const char* filename, const char* extension)
{
  const char* file_extension = strrchr(filename, '.');
  if (!file_extension || !extension)
  {
    printf("File has no extension: %s\n", filename);
    return false;
  }
  else
    file_extension++;

  if (strcmp(file_extension, extension) == 0) return true;
  return false;
}

static char* app_path;
void wb_file_set_app_path(const char* path)
{
  if (path == NULL) return;
  if (app_path != NULL) free(app_path);
  app_path = (char*)malloc(strlen(path) + 1);
  strcpy(app_path, path);

  printf("Set default resource path to: %s\n", app_path);
}

void wb_file_get_path(const char* filename, char* file_with_path)
{
  if (file_with_path == 0)
  {
    printf("file_with_path unallocated in wb_file_get_path\n");
    return;
  }
  file_with_path[0] = 0;

  char path[512];
  path[0] = 0;

#if TARGET_OS_MAC || TARGET_OS_IPHONE

  // Use the path as given if it exists, otherwise look inside the app bundle.
  if (access(filename, R_OK) == 0)
  {
    snprintf(path, sizeof(path), "%s", filename);
  }
  else
  {
    CFStringRef name = CFStringCreateWithCString(NULL, filename, kCFStringEncodingUTF8);
    CFBundleRef bundle = CFBundleGetMainBundle();
    CFURLRef url = name && bundle ? CFBundleCopyResourceURL(bundle, name, NULL, NULL) : NULL;
    if (name) CFRelease(name);
    if (!url)
    {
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
  if (app_path == 0)
  {
    printf("app_path not allocated. File Search disabled.\n");
    return;
  }
  sprintf(path, "%sresources\\%s", app_path, filename);
#endif

  strcpy(file_with_path, path);
}
