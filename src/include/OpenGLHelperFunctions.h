#ifndef WITHBONES_OpenGlHelperFunctions_h
#define WITHBONES_OpenGlHelperFunctions_h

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

/*
 OpenGLHelperFunctions
 Helper Functions for OpenGL
 
 Provides some extensions to OpenGl for faster matrices in a 2D scene, 
 matrix-blending for skeletal animation systems and extended colour tools.
 */

#include "ObjCTypes.h"

 
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if TARGET_OS_MAC && !TARGET_OS_IPHONE
//OSX
#include <OpenGL/gl.h>
#elif TARGET_OS_IPHONE
//IOS
#import <OpenGLES/ES1/gl.h>
#elif defined(__linux__)
#include <GL/gl.h>
#else
//probably windows
#include <Windows.h>
#include <gl/GL.h>
#endif
#include "ObjCTypes.h"

float GetAbsoluteTime(void);

#endif
