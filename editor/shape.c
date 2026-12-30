// How shapes follow the picture
//
// Usually a corner has the same place in both. But the piece could have been scaled, or cut
// from another part of the picture since. So when shape_move_cut_corner moves a corner in the
// picture, its place in the shape moves by the same distance times the piece's scale.

#include "shape.h"
#include <math.h>
#include "geometry.h"
#include "layout.h"

static void set_cut_corner(int layer, int corner, wb_point_t to);
static bool is_new(int layer);
static wb_size_t measure(int layer);
static wb_point_t corner_of(int layer, int corner);

// ---- In the picture ----

void shape_get_cut(int layer, wb_point_t corners[4])
{
  for (int i = 0; i < 4; i++)
  {
    wb_uv_t uv = wb_layer_get_corner(wb_sprite_layer_at(project.sprite, layer), i).uv;
    corners[i] = wb_point(uv.u, uv.v * project_picture_height());
  }
}

void shape_move_cut_corner(int layer, int corner, wb_point_t to)
{
  const wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  // A corner that follows another layer is part of that one's shape, and stays joined to it.
  int follows = wb_layer_get_corner(self, corner).follows;
  wb_vertex_t scale = shape_get_scale(follows != WB_NO_LAYER ? follows : layer);
  wb_vertex_t middle = shape_get_middle(layer);
  wb_point_t cut[4], place = corner_of(layer, corner), pivot = wb_layer_get_layout(self).pivot;
  shape_get_cut(layer, cut);
  place.x = to.x * scale.x + (place.x - cut[corner].x * scale.x);
  place.y = to.y * scale.y + (place.y - cut[corner].y * scale.y);
  set_cut_corner(layer, corner, to);
  shape_move_corner(layer, corner, place);

  // A pivot that nobody has moved stays in the middle.
  if (distance_between(pivot, wb_point(middle.x, middle.y)) > 1e-4f) return;
  middle = shape_get_middle(layer);
  layout_move_pivot(layer, wb_point(middle.x, middle.y));
}

void shape_move_cut(int layer, wb_point_t distance)
{
  wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  bool comes_too = is_new(layer);
  wb_point_t cut[4];
  shape_get_cut(layer, cut);
  for (int i = 0; i < 4; i++)
  {
    set_cut_corner(layer, i, plus(cut[i], distance));
    if (comes_too) shape_move_corner(layer, i, plus(corner_of(layer, i), distance));
  }
  if (!comes_too) return;
  wb_layout_t layout = wb_layer_get_layout(self);
  layout.pivot = plus(layout.pivot, distance);
  wb_layer_set_layout(self, layout);
}

static void set_cut_corner(int layer, int corner, wb_point_t to)
{
  wb_layer_set_uv(wb_sprite_layer_at(project.sprite, layer), corner, to.x, to.y / project_picture_height());
}

// Whether nobody has put it anywhere, or hung anything from it.
static bool is_new(int layer)
{
  wb_layout_t layout = wb_layer_get_layout(wb_sprite_layer_at(project.sprite, layer));
  if (layout.position.x != 0 || layout.position.y != 0 || layout.rotation != 0) return false;
  for (int i = 0; i < wb_sprite_layer_count(project.sprite); i++)
  {
    const wb_layer_t* other = wb_sprite_layer_at(project.sprite, i);
    if (wb_layer_get_parent(other) == layer) return false;
    for (int corner = 0; corner < 4; corner++)
    {
      int follows = wb_layer_get_corner(other, corner).follows;
      if (follows == layer || (i == layer && follows != WB_NO_LAYER)) return false;
    }
  }
  return true;
}

// ---- The shape ----

void shape_move_corner(int layer, int corner, wb_point_t to)
{
  wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  wb_uv_t uv = wb_layer_get_corner(self, corner).uv;
  wb_layer_set_vertex(self, corner, to.x, to.y);
  wb_layer_set_uv(self, corner, uv.u, uv.v);
}

wb_vertex_t shape_get_scale(int layer)
{
  wb_size_t scale = measure(layer);
  // When only one way can be measured, the other is probably the same.
  if (scale.width == 0) scale.width = scale.height;
  if (scale.height == 0) scale.height = scale.width;
  if (scale.width == 0) scale = wb_size(1, 1);
  return (wb_vertex_t){.x = scale.width, .y = scale.height, .z = 1};
}

bool shape_has_two_scales(int layer)
{
  wb_size_t scale = measure(layer);
  return scale.width != 0 && scale.height != 0;
}

// Compares the shape with the picture. Corners that follow other layers are left out, because
// they are part of the shapes of those. Without them there could be nothing to measure across
// or up, and that gives 0.
static wb_size_t measure(int layer)
{
  wb_point_t cut[4];
  shape_get_cut(layer, cut);
  wb_size_t before = {0, 0}, now = {0, 0};
  for (int i = 0; i < 16; i++)
  {
    int a = i / 4, b = i % 4;
    const wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
    if (wb_layer_get_corner(self, a).follows != WB_NO_LAYER) continue;
    if (wb_layer_get_corner(self, b).follows != WB_NO_LAYER) continue;
    wb_point_t apart = minus(cut[a], cut[b]), apart_now = minus(corner_of(layer, a), corner_of(layer, b));
    before.width = fmaxf(before.width, fabsf(apart.x));
    before.height = fmaxf(before.height, fabsf(apart.y));
    now.width = fmaxf(now.width, fabsf(apart_now.x));
    now.height = fmaxf(now.height, fabsf(apart_now.y));
  }
  const float least = 0.5f / project_pixels();
  wb_size_t scale = {0, 0};
  if (before.width > least) scale.width = now.width / before.width;
  if (before.height > least) scale.height = now.height / before.height;
  return scale;
}

wb_vertex_t shape_get_middle(int layer)
{
  wb_point_t corners[4];
  for (int i = 0; i < 4; i++)
    corners[i] = corner_of(layer, i);
  wb_point_t middle = middle_of_corners(corners);
  return wb_vertex_xy(middle.x, middle.y);
}

static wb_point_t corner_of(int layer, int corner)
{
  wb_vertex_t position = wb_layer_get_corner(wb_sprite_layer_at(project.sprite, layer), corner).position;
  return wb_point(position.x, position.y);
}
