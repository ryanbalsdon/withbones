// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_OPENGL_H
#define WB_OPENGL_H

/*
 OpenGLHelperFunctions
 Helper Functions for OpenGL

 Provides some extensions to OpenGl for faster matrices in a 2D scene,
 matrix-blending for skeletal animation systems and extended colour tools.
 */

#include <withbones/types.h>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if TARGET_OS_MAC && !TARGET_OS_IPHONE
// OSX
#include <OpenGL/gl.h>
#elif TARGET_OS_IPHONE
// IOS
#import <OpenGLES/ES1/gl.h>
#elif defined(__linux__)
#include <GL/gl.h>
#else
// probably windows
#include <Windows.h>
#include <gl/GL.h>
#endif
#include <withbones/types.h>

float wb_get_absolute_time(void);

#endif
