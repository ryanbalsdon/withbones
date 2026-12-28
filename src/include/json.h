#ifndef WB_JSON_H
#define WB_JSON_H

// Include yyjson only through this header so that every file, including the
// one that compiles the library, sees the same options.
#define YYJSON_DISABLE_FILE 1
#define YYJSON_DISABLE_INCR_READER 1
#define YYJSON_DISABLE_NON_STANDARD 1
#define YYJSON_DISABLE_UTILS 1
#include "../../vendor/yyjson/src/yyjson.h"

#endif
