#ifndef WITHBONES_ObjCTypes_h
#define WITHBONES_ObjCTypes_h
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


#include <float.h>
#if TARGET_OS_MAC
#include <stdbool.h>
#endif
#ifndef bool
#define bool int
#endif

#ifdef _MSC_VER
#undef _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES
#define _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES 1
#endif

#ifndef M_PI
#define M_E 2.71828182845904523536
#define M_LOG2E 1.44269504088896340736
#define M_LOG10E 0.434294481903251827651
#define M_LN2 0.693147180559945309417
#define M_LN10 2.30258509299404568402
#define M_PI 3.14159265358979323846
#define M_PI_2 1.57079632679489661923
#define M_PI_4 0.785398163397448309616
#define M_1_PI 0.318309886183790671538
#define M_2_PI 0.636619772367581343076
#define M_1_SQRTPI 0.564189583547756286948
#define M_2_SQRTPI 1.12837916709551257390
#define M_SQRT2 1.41421356237309504880
#define M_SQRT_2 0.707106781186547524401
#endif

#define tmalloc(TYPE) ((TYPE*)malloc(sizeof(TYPE)))

#ifndef YES
#define YES 1
#endif

#ifndef NO
#define NO 0
#endif

#ifndef INFINITY
#define INFINITY FLT_MAX
#endif

#ifndef nil
#define nil 0
#endif

typedef struct {
    float x;
    float y;
} WithBones_Point;

typedef struct {
    float width;
    float height;
} WithBones_Size;

typedef struct {
    WithBones_Point origin;
    WithBones_Size size;
} WithBones_Rect;

#ifdef _MSC_VER
#define inline __inline
#endif


static inline WithBones_Point WithBones_Point_Make(float x, float y) {
    WithBones_Point p;
    p.x = x;
    p.y = y;
    return p;
}

static inline WithBones_Size WithBones_Size_Make(float width, float height) {
    WithBones_Size size;
    size.width = width;
    size.height = height;
    return size;
}

static inline WithBones_Rect WithBones_Rect_Make(float x, float y, float width, float height) {
    WithBones_Rect rect;
    rect.origin.x = x;
    rect.origin.y = y;
    rect.size.width = width;
    rect.size.height = height;
    return rect;
}

#endif
