// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#include "opengl.h"
#include <time.h>

float wb_get_absolute_time() { return ((float)clock()) / (float)CLOCKS_PER_SEC; }
