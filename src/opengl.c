// Copyright 2012 Ryan Balsdon. Licensed under the GNU GPL, version 3 or later. See COPYING.

// Everything the library draws becomes a mesh first. This file puts meshes on the
// screen. A program that draws them some other way, such as the web viewer, can
// leave it out.

#include <withbones/blaster.h>
#include "opengl.h"
#include <stdio.h>

void wb_mesh_render_with_tex_id(wb_mesh_t* self, int texture_id)
{
  int bound_texture = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound_texture);
  if (texture_id != bound_texture) glBindTexture(GL_TEXTURE_2D, texture_id);

  glVertexPointer(3, GL_FLOAT, 0, wb_mesh_get_vertex_buffer(self));
  glTexCoordPointer(2, GL_FLOAT, 0, wb_mesh_get_tex_coord_buffer(self));
  glEnableClientState(GL_COLOR_ARRAY);
  glColorPointer(4, GL_FLOAT, 0, wb_mesh_get_colour_buffer(self));
  glDrawArrays(GL_TRIANGLES, 0, wb_mesh_vertex_count(self));
  glDisableClientState(GL_COLOR_ARRAY);

  int gl_error = glGetError();
  if (gl_error) printf("GL Error in wb_mesh_render_with_tex_id: 0x%x\n", gl_error);
}

void wb_sprite_render_at_point(wb_sprite_t* self, wb_point_t lower_left)
{
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(self);
  glPushMatrix();
  glTranslatef(lower_left.x, lower_left.y, 0);
  wb_mesh_render_with_tex_id(mesh, wb_texture_get_id(wb_sprite_get_texture(self)));
  glPopMatrix();
}

void wb_blaster_render(wb_blaster_t* self, wb_texture_t* texture)
{
  if (wb_blaster_particle_count(self) == 0) return;
  wb_mesh_render_with_tex_id(wb_blaster_render_to_mesh(self), wb_texture_get_id(texture));
  // Drawing with a colour array leaves the current colour undefined.
  glColor4f(1, 1, 1, 1);
}
