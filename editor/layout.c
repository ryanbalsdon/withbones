// How the layout is changed
//
// A layer's layout turns its shape around the pivot and then moves it, inside its parent.
// These functions work out what has to change so that only one thing seems to.
//
// layout_scale is the longest. It changes the corners, because a layout has no scale of its
// own. That way nothing is stretched twice, and children do not lean over when they turn.

#include "layout.h"
#include <stdlib.h>
#include "geometry.h"
#include "pieces.h"
#include "shape.h"

static const wb_matrix_t* bone_of(int layer);
static wb_matrix_t bone_for_corner(int layer, int corner);
static void place_corner(int layer, int corner, wb_point_t place);
static bool scales_with(int layer, int corner, int resized);
static wb_point_t scaled(wb_point_t point, wb_point_t around, wb_point_t scale);
static wb_point_t turned(wb_point_t point, float degrees);

wb_mesh_t* layout_mesh(void)
{
  wb_sprite_reset_animation_selection(project.sprite, NULL);
  return wb_sprite_render_to_mesh(project.sprite);
}

// ---- The bone ----

void layout_move_pivot(int layer, wb_point_t to)
{
  wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  wb_layout_t layout = wb_layer_get_layout(self);
  // Turning around another point moves the piece by the difference, so move it back.
  wb_point_t distance = minus(to, layout.pivot);
  wb_point_t slip = minus(distance, turned(distance, layout.rotation));
  layout.pivot = to;
  layout.position = minus(layout.position, slip);
  wb_layer_set_layout(self, layout);
}

void layout_put(int layer, const wb_matrix_t* bone)
{
  layout_mesh();
  wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  wb_layout_t layout = wb_layer_get_layout(self);
  int parent = wb_layer_get_parent(self);
  wb_matrix_t under = parent == WB_NO_LAYER ? wb_matrix_identity() : *bone_of(parent);
  wb_point_t across =
      wb_matrix_untransform_direction(&under, wb_matrix_transform_direction(bone, wb_point(1, 0)));
  wb_point_t pivot = unmove_by_bone(&under, move_by_bone(bone, layout.pivot));
  layout.position = tidy_point(minus(pivot, layout.pivot));
  layout.rotation = tidy(atan2f(across.y, across.x) * 180 / (float)M_PI);
  wb_layer_set_layout(self, layout);
}

static const wb_matrix_t* bone_of(int layer)
{
  return wb_layer_get_matrix(wb_sprite_layer_at(project.sprite, layer));
}

// ---- Scale ----

void layout_scale(int layer, float across, float up)
{
  wb_sprite_t* sprite = project.sprite;
  const int count = wb_sprite_layer_count(sprite);
  wb_point_t(*places)[4] = malloc(count * sizeof(*places)); // on the screen, of every corner
  if (places == NULL) return;
  layout_mesh();
  for (int i = 0; i < count; i++)
    wb_sprite_get_outline(sprite, i, places[i]);
  const wb_matrix_t bone = *bone_of(layer);
  const wb_point_t scale = wb_point(across, up);
  const wb_point_t pivot = wb_layer_get_layout(wb_sprite_layer_at(sprite, layer)).pivot;

  // Children stay attached by their pivots.
  for (int i = 0; i < count; i++)
  {
    wb_layer_t* child = wb_sprite_layer_at(sprite, i);
    if (wb_layer_get_parent(child) != layer) continue;
    wb_layout_t layout = wb_layer_get_layout(child);
    wb_point_t joint = plus(layout.pivot, layout.position);
    layout.position = tidy_point(minus(scaled(joint, pivot, scale), layout.pivot));
    wb_layer_set_layout(child, layout);
  }

  // Their bones have moved, so find each corner's new place on the screen and work back.
  layout_mesh();
  for (int i = 0; i < count; i++)
  {
    for (int corner = 0; corner < 4; corner++)
    {
      if (!scales_with(i, corner, layer)) continue;
      wb_point_t in_shape = unmove_by_bone(&bone, places[i][corner]);
      place_corner(i, corner, move_by_bone(&bone, scaled(in_shape, pivot, scale)));
    }
  }
  free(places);
}

// The scaled layer's own corners do, except where they are joined to what it hangs from. So do
// the corners of anything below it that are joined to it.
static bool scales_with(int layer, int corner, int resized)
{
  int follows = wb_layer_get_corner(wb_sprite_layer_at(project.sprite, layer), corner).follows;
  if (layer == resized) return follows == WB_NO_LAYER || pieces_is_below(follows, resized);
  return follows == resized && pieces_is_below(layer, resized);
}

static wb_point_t scaled(wb_point_t point, wb_point_t around, wb_point_t scale)
{
  return wb_point(around.x + (point.x - around.x) * scale.x, around.y + (point.y - around.y) * scale.y);
}

// ---- Joints ----

void layout_follow(int layer, int corner, int other, bool halfway)
{
  wb_point_t places[4];
  layout_mesh();
  wb_sprite_get_outline(project.sprite, layer, places);
  wb_sprite_follow(project.sprite, project_layer_name(layer), corner,
                   other != WB_NO_LAYER ? project_layer_name(other) : NULL, halfway);
  place_corner(layer, corner, places[corner]);
}

bool layout_corners_touch(int layer, int corner, int other)
{
  if (project_is_bone(layer) || project_is_bone(other)) return false;
  const float touching = 2.5f / project_pixels();
  wb_point_t mine[4], theirs[4];
  wb_sprite_get_outline(project.sprite, layer, mine);
  wb_sprite_get_outline(project.sprite, other, theirs);
  for (int i = 0; i < 4; i++)
    if (distance_between(mine[corner], theirs[i]) <= touching) return true;
  return false;
}

// ---- Helpers ----

// Changes the shape so that the corner is at this place on the screen.
static void place_corner(int layer, int corner, wb_point_t place)
{
  wb_matrix_t bone = bone_for_corner(layer, corner);
  if (wb_matrix_is_flat(&bone)) return;
  wb_vertex_t now = wb_layer_get_corner(wb_sprite_layer_at(project.sprite, layer), corner).position;
  wb_point_t to = unmove_by_bone(&bone, place);
  if (distance_between(to, wb_point(now.x, now.y)) < 2e-6f) return; // it is there already
  shape_move_corner(layer, corner, tidy_point(to));
}

static wb_matrix_t bone_for_corner(int layer, int corner)
{
  wb_corner_t info = wb_layer_get_corner(wb_sprite_layer_at(project.sprite, layer), corner);
  if (info.follows == WB_NO_LAYER) return *bone_of(layer);
  if (info.halfway) return wb_matrix_halfway(bone_of(layer), bone_of(info.follows));
  return *bone_of(info.follows);
}

static wb_point_t turned(wb_point_t point, float degrees)
{
  float angle = degrees * (float)M_PI / 180, s = sinf(angle), c = cosf(angle);
  return wb_point(point.x * c - point.y * s, point.x * s + point.y * c);
}
