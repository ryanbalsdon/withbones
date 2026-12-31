// Everything the library draws becomes a mesh first. wb_mesh_render_with_tex_id puts
// a mesh on the screen, and the others that draw use it. The textures it puts on them
// are given to OpenGL here too.
//
// This is the only file that calls OpenGL. WB_MESH_ONLY leaves all of it out, for
// programs that draw meshes some other way.

#ifndef WB_MESH_ONLY

#include <withbones/blaster.h>
#include "opengl.h"
#include <stdio.h>

void wb_mesh_render_with_tex_id(wb_mesh_t* self, int texture_id)
{
  int bound_texture = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound_texture);
  if (texture_id != bound_texture) glBindTexture(GL_TEXTURE_2D, texture_id);

  const int vertices = wb_mesh_vertex_count(self);
  glEnableClientState(GL_COLOR_ARRAY);
  for (int first = 0; first < vertices;)
  {
    int count = vertices - first;
#ifdef __EMSCRIPTEN__
    // Emscripten interleaves the nine floats per vertex in a 2 MiB buffer.
    // Split at triangle boundaries and start each draw at zero in that buffer.
    const int limit = 3 * 16384;
    if (count > limit) count = limit;
#endif
    glVertexPointer(3, GL_FLOAT, 0, wb_mesh_get_positions(self) + first);
    glTexCoordPointer(2, GL_FLOAT, 0, wb_mesh_get_uvs(self) + first);
    glColorPointer(4, GL_FLOAT, 0, wb_mesh_get_colours(self) + first);
    glDrawArrays(GL_TRIANGLES, 0, count);
    first += count;
  }
  glDisableClientState(GL_COLOR_ARRAY);

  int gl_error = glGetError();
  if (gl_error != 0) fprintf(stderr, "GL Error in wb_mesh_render_with_tex_id: 0x%x\n", gl_error);
}

void wb_sprite_render_at_point(wb_sprite_t* self, wb_texture_t* texture, wb_point_t lower_left)
{
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(self);
  glPushMatrix();
  glTranslatef(lower_left.x, lower_left.y, 0);
  wb_mesh_render_with_tex_id(mesh, wb_texture_get_id(texture));
  glPopMatrix();
}

void wb_blaster_render(wb_blaster_t* self, wb_texture_t* texture)
{
  if (wb_blaster_particle_count(self) == 0) return;
  wb_mesh_render_with_tex_id(wb_blaster_render_to_mesh(self), wb_texture_get_id(texture));
  // Drawing with a colour array leaves the current colour undefined.
  glColor4f(1, 1, 1, 1);
}

unsigned int wb_opengl_add_texture(wb_image_t image)
{
  int bound = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
  unsigned int id = 0;
  glGenTextures(1, &id);
  glBindTexture(GL_TEXTURE_2D, id);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
               image.pixels);
  glBindTexture(GL_TEXTURE_2D, bound);
  return id;
}

void wb_opengl_delete_texture(unsigned int id)
{
  glDeleteTextures(1, &id);
}

#endif
