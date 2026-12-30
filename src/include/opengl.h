#ifndef WB_OPENGL_H
#define WB_OPENGL_H

// Everything that the rest of the library needs from OpenGL. With WB_MESH_ONLY there is no OpenGL, and
// textures only keep their pixels.

#include <withbones/texture.h>

#ifdef WB_MESH_ONLY

static inline unsigned int wb_opengl_add_texture(wb_image_t image)
{
  return 0;
}

static inline void wb_opengl_delete_texture(unsigned int id)
{
}

#else

// Returns OpenGL's name for it. The colours should already be multiplied by alpha.
unsigned int wb_opengl_add_texture(wb_image_t image);
void wb_opengl_delete_texture(unsigned int id);

// Each system keeps its header somewhere else.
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

#endif
