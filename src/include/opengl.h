// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

#ifndef WB_OPENGL_H
#define WB_OPENGL_H

// Includes OpenGL from wherever each system keeps it.

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if TARGET_OS_IPHONE
#include <OpenGLES/ES1/gl.h>
#elif defined(__APPLE__)
#include <OpenGL/gl.h>
#elif defined(__linux__) || defined(__EMSCRIPTEN__)
#include <GL/gl.h>
#else
#include <Windows.h>
#include <gl/GL.h>
#endif

#endif
