// How the sprite is posed
//
// pose_run listens to the mouse, draws the sprite exactly as a game would, and then draws
// the handles over it. Dragging a layer changes one kind of movement, which is the chosen
// tool. pose_set puts that in the layer's layout, or in a keyframe while animating.
//
// A layer moves inside its parent. So start_drag remembers the parent's bone, and
// continue_drag uses it to turn the mouse's movement into the layer's. It always works from
// where the drag started, so nothing drifts.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "canvas.h"
#include "geometry.h"
#include "input.h"
#include "keys.h"
#include "layout.h"
#include "pose.h"
#include "rect.h"
#include "shape.h"
#include "theme.h"

typedef enum {
  HANDLE_NONE,
  HANDLE_PIECE,
  HANDLE_PIVOT,
  HANDLE_RING,
  HANDLE_CORNER,
  HANDLE_SIDE,
  HANDLE_END
} handle_t;

static struct {
  bool is_on, has_moved;
  handle_t handle;
  wb_point_t press, pivot; // in the sprite
  wb_matrix_t parent;
  wb_vertex_t pose[WB_KEYFRAME_TYPE_COUNT];     // what is being edited
  wb_vertex_t combined[WB_KEYFRAME_TYPE_COUNT]; // everything that moves the layer
  float last_angle, turned;                     // in degrees
} drag;

static wb_mesh_t* ghost;

static void draw_ghosts(void);
static void draw_selection(handle_t hovered);
static void draw_lines_to_children(int layer);
static void start_drag(handle_t handle);
static void continue_drag(void);
static void move(wb_point_t distance);
static void rotate(void);
static void scale(void);
static void move_pivot(wb_point_t distance);
static handle_t handle_at_mouse(void);
static bool is_visible_at_mouse(int layer);
static wb_matrix_t parent_bone(int layer);
static wb_vertex_t movement_of(int layer, wb_keyframe_type_t type);
static float angle_at_mouse(wb_point_t pivot);
static void set(wb_keyframe_type_t type, wb_vertex_t value);

wb_colour_t pose_colour(wb_keyframe_type_t type)
{
  static const unsigned int colours[WB_KEYFRAME_TYPE_COUNT] = {0x62B6FF, 0xFF7A66, 0xFFC94D,
                                                               0x6FDC8C, 0xC79BFF, 0xFF9AD5};
  return colour(colours[type]);
}

void pose_choose_tool(wb_keyframe_type_t type)
{
  if (type != WB_KEYFRAME_TYPE_ALPHA && type != WB_KEYFRAME_TYPE_Z) project.tool = type;
}

bool pose_run(wb_rect_t area, touch_t touch)
{
  (void)area;
  pose_mesh(project.time); // so that the bones are up to date
  handle_t handle = HANDLE_NONE;
  int over = WB_NO_LAYER;
  if (touch.over && !touch.held) handle = handle_at_mouse();
  if (touch.over && !touch.held && (handle == HANDLE_NONE || handle == HANDLE_PIECE))
    over = pose_layer_at_mouse(false);
  if (touch.pressed)
  {
    project.is_playing = false;
    handle = handle_at_mouse();
    // The selected piece keeps the mouse even where another is in front, so that a small
    // piece behind a large one can be dragged once it is selected in the list.
    if (handle == HANDLE_NONE || (handle == HANDLE_PIECE && input.alt))
    {
      int layer = pose_layer_at_mouse(input.alt);
      if (layer != WB_NO_LAYER) project_select(layer);
      handle = layer != WB_NO_LAYER ? HANDLE_PIECE : HANDLE_NONE;
    }
    if (handle != HANDLE_NONE) start_drag(handle);
  }
  bool pans = !drag.is_on;
  if (drag.is_on && touch.held) continue_drag();
  // A click without a drag means the piece in front, after all.
  if (drag.is_on && touch.released && !drag.has_moved && drag.handle == HANDLE_PIECE && !input.alt)
  {
    int layer = pose_layer_at_mouse(false);
    if (layer != WB_NO_LAYER) project_select(layer);
  }

  if (project.mode == MODE_ANIMATE && project.shows_ghosts && !project.is_playing) draw_ghosts();
  draw_picture(pose_mesh(project.time), project.texture, canvas_origin(), canvas_zoom());
  if (over != WB_NO_LAYER && over != project.layer && !project.is_playing)
  {
    wb_point_t corners[4];
    wb_sprite_get_outline(project.sprite, over, corners);
    canvas_draw_outline(corners, 1.5f, faded(COLOUR_CREAM, 0.8f));
    canvas_show_note(project_layer_name(over));
  }
  if (!project.is_playing) draw_selection(drag.is_on ? drag.handle : handle);
  if (touch.over && handle != HANDLE_NONE) ui_set_cursor(CURSOR_HAND);
  if (!touch.held || touch.released) drag.is_on = false;
  return pans;
}

wb_rect_t pose_bounds(void)
{
  // The view does not depend on the time.
  wb_mesh_t* mesh = layout_mesh();
  return wb_mesh_vertex_count(mesh) > 0 ? wb_mesh_bounds(mesh) : cut_bounds();
}

void pose_cancel(void)
{
  drag.is_on = false;
}

bool pose_is_on_handle(void)
{
  if (drag.is_on) return true;
  pose_mesh(project.time); // so that the bones are up to date
  const handle_t handle = handle_at_mouse();
  return handle != HANDLE_NONE && handle != HANDLE_PIECE;
}

// ---- What is being edited ----

wb_vertex_t pose_get(int layer, wb_keyframe_type_t type)
{
  if (project.mode == MODE_ANIMATE) return keys_get_pose(layer, type);
  wb_layout_t layout = wb_layer_get_layout(wb_sprite_layer_at(project.sprite, layer));
  switch (type)
  {
  case WB_KEYFRAME_TYPE_TRANSLATION:
    return wb_vertex_xy(layout.position.x, layout.position.y);
  case WB_KEYFRAME_TYPE_ROTATION:
    return wb_vertex_z(layout.rotation);
  case WB_KEYFRAME_TYPE_SCALE:
    return shape_get_scale(layer);
  case WB_KEYFRAME_TYPE_ALPHA:
    return (wb_vertex_t){.x = keys_find_alpha(layer, "", 0)};
  case WB_KEYFRAME_TYPE_Z:
    return wb_vertex_z(wb_layer_get_z(wb_sprite_layer_at(project.sprite, layer)));
  default:
    return wb_vertex_xy(layout.pivot.x, layout.pivot.y);
  }
}

void pose_set(int layer, wb_keyframe_type_t type, wb_vertex_t value)
{
  if (project.mode == MODE_ANIMATE)
  {
    keys_set_pose(layer, type, value);
    return;
  }
  wb_layer_t* self = wb_sprite_layer_at(project.sprite, layer);
  wb_layout_t layout = wb_layer_get_layout(self);
  wb_vertex_t scale = shape_get_scale(layer);
  switch (type)
  {
  case WB_KEYFRAME_TYPE_TRANSLATION:
    layout.position = wb_point(value.x, value.y);
    wb_layer_set_layout(self, layout);
    break;
  case WB_KEYFRAME_TYPE_ROTATION:
    layout.rotation = value.z;
    wb_layer_set_layout(self, layout);
    break;
  case WB_KEYFRAME_TYPE_SCALE:
    layout_scale(layer, value.x / scale.x, value.y / scale.y);
    break;
  case WB_KEYFRAME_TYPE_ALPHA:
    wb_layer_set_alpha(self, value.x);
    break;
  case WB_KEYFRAME_TYPE_Z:
    wb_layer_set_z(self, lroundf(value.z));
    break;
  default:
    layout_move_pivot(layer, wb_point(value.x, value.y));
    break;
  }
}

// ---- Draw ----

wb_mesh_t* pose_mesh(float time)
{
  if (project.mode != MODE_ANIMATE || project.animation[0] == '\0') return layout_mesh();
  wb_sprite_reset_animation_selection(project.sprite, project.animation);
  wb_sprite_set_time(project.sprite, keys_drawn_time(project.animation, time));
  return wb_sprite_render_to_mesh(project.sprite);
}

// Blue for the poses before this one, and red for those after it.
static void draw_ghosts(void)
{
  enum { AT_ONCE = 96 };
  if (ghost == NULL) ghost = wb_mesh_alloc();
  float length = wb_sprite_get_animation_length(project.sprite, project.animation);
  static const int order[4] = {-2, 2, -1, 1};
  for (int i = 0; i < 4; i++)
  {
    float time = project.time + order[i] * 0.1f;
    if (time < 0 || time > length) continue;
    wb_colour_t tint = order[i] < 0 ? colour(0x4DA3FF) : colour(0xFF6A5A);
    tint.alpha = abs(order[i]) == 1 ? 0.35f : 0.18f;
    const wb_mesh_t* mesh = pose_mesh(time);
    wb_colour_t colours[AT_ONCE];
    wb_mesh_remove_vertices(ghost);
    int total = wb_mesh_vertex_count(mesh);
    for (int start = 0; start < total; start += AT_ONCE)
    {
      int count = total - start < AT_ONCE ? total - start : AT_ONCE;
      for (int j = 0; j < count; j++)
      {
        colours[j] = tint;
        colours[j].alpha *= wb_mesh_get_colours(mesh)[start + j].alpha;
      }
      wb_mesh_add_vertices(ghost, wb_mesh_get_positions(mesh) + start, wb_mesh_get_uvs(mesh) + start, colours,
                           count);
    }
    draw_picture(ghost, project.texture, canvas_origin(), canvas_zoom());
  }
}

static void draw_selection(handle_t hovered)
{
  int layer = project.layer;
  if (layer == WB_NO_LAYER) return;
  wb_point_t corners[4], screen[4];
  wb_sprite_get_outline(project.sprite, layer, corners);
  for (int i = 0; i < 4; i++)
    screen[i] = canvas_to_screen(corners[i]);
  wb_point_t pivot = canvas_to_screen(pose_pivot(layer));
  if (project_is_bone(layer))
    draw_lines_to_children(layer);
  else
    canvas_draw_outline(corners, 1.8f, COLOUR_SELECTED);
  int parent = wb_layer_get_parent(wb_sprite_layer_at(project.sprite, layer));
  if (parent != WB_NO_LAYER &&
      (project_is_bone(parent) || !wb_layer_is_hidden(wb_sprite_layer_at(project.sprite, parent))))
  {
    // Shows what it hangs from.
    wb_point_t above = canvas_to_screen(pose_pivot(parent));
    draw_dashed_line(above, pivot, 1.6f, faded(COLOUR_CREAM, 0.75f));
    skin_icon(ICON_PIVOT, above, 14, faded(COLOUR_CREAM, 0.75f), 0, 0);
  }

  wb_colour_t ink = pose_colour(project.tool);
  bool on_pivot = hovered == HANDLE_PIVOT;
  bool held = drag.is_on;
  switch (project.tool)
  {
  case WB_KEYFRAME_TYPE_TRANSLATION:
    skin_icon(ICON_MOVE, pivot, 30, COLOUR_EDGE, on_pivot, held);
    skin_icon(ICON_MOVE, pivot, 24, ink, on_pivot, held);
    break;
  case WB_KEYFRAME_TYPE_ROTATION: {
    wb_vertex_t turn = movement_of(layer, WB_KEYFRAME_TYPE_ROTATION);
    float angle = turn.z * (float)M_PI / 180;
    wb_point_t knob =
        wb_point(pivot.x + cosf(angle) * POSE_RING_RADIUS, pivot.y + sinf(angle) * POSE_RING_RADIUS);
    draw_ring(pivot, POSE_RING_RADIUS, 5, faded(COLOUR_EDGE, 0.6f));
    draw_ring(pivot, POSE_RING_RADIUS, hovered == HANDLE_RING ? 3.4f : 2.2f, ink);
    if (held && drag.has_moved) draw_line(pivot, input.mouse, 1.5f, faded(ink, 0.8f));
    skin_knob(knob, ink, hovered == HANDLE_RING, 0);
    skin_icon(ICON_PIVOT, pivot, 18, ink, 0, 0);
    break;
  }
  case WB_KEYFRAME_TYPE_SCALE:
    for (int i = 0; i < 4 && !project_is_bone(layer); i++)
    {
      wb_point_t a = screen[around[i]], b = screen[around[(i + 1) % 4]];
      skin_plate(PLATE_FLAT, rect_around(wb_point((a.x + b.x) / 2, (a.y + b.y) / 2), 16, 16), COLOUR_EDGE, 0,
                 1);
      skin_icon(ICON_KEY + WB_KEYFRAME_TYPE_SCALE, wb_point((a.x + b.x) / 2, (a.y + b.y) / 2), 14, ink, 0, 0);
      skin_knob(screen[i], ink, 0, 0);
    }
    skin_icon(ICON_PIVOT, pivot, 18, faded(ink, 0.8f), 0, 0);
    break;
  default:
    skin_icon(ICON_PIVOT, pivot, 36, COLOUR_EDGE, on_pivot, held);
    skin_icon(ICON_PIVOT, pivot, 30, ink, on_pivot, held);
    break;
  }
}

// Shows what a bone moves, because it has no picture of its own to see.
static void draw_lines_to_children(int layer)
{
  wb_point_t pivot = canvas_to_screen(pose_pivot(layer));
  for (int i = 0; i < wb_sprite_layer_count(project.sprite); i++)
  {
    if (wb_layer_get_parent(wb_sprite_layer_at(project.sprite, i)) != layer) continue;
    draw_line(pivot, canvas_to_screen(pose_pivot(i)), 2, COLOUR_SELECTED);
  }
}

void pose_run_tools(wb_rect_t area)
{
  static const struct {
    wb_keyframe_type_t tool;
    icon_t icon;
    const char* label;
    int key;
  } tools[4] = {{WB_KEYFRAME_TYPE_TRANSLATION, ICON_MOVE, "Move (W)", GLFW_KEY_W},
                {WB_KEYFRAME_TYPE_ROTATION, ICON_ROTATE, "Rotate (E)", GLFW_KEY_E},
                {WB_KEYFRAME_TYPE_SCALE, ICON_SCALE, "Scale (R)", GLFW_KEY_R},
                {WB_KEYFRAME_TYPE_PIVOT, ICON_PIVOT, "Pivot: what it turns around (T)", GLFW_KEY_T}};
  wb_rect_t bar = wb_rect(area.origin.x + 10, top_of(area) - 170, 42, 160);
  ui_touch("pose tools", bar);
  skin_plate(PLATE_FLAT, bar, faded(COLOUR_PANEL, 0.94f), 0, 0);
  wb_rect_t rest = inside(bar, 4);
  for (int i = 0; i < 4; i++)
  {
    wb_rect_t button = inside(cut_top(&rest, 38), 1.5f);
    if (ui_icon_button(button, tools[i].icon, tools[i].label, project.tool == tools[i].tool))
      project.tool = tools[i].tool;
    if (!ui_is_busy() && !input.control && input_take_key(tools[i].key)) project.tool = tools[i].tool;
    // A stripe of the colour that its keyframes have.
    draw_rect(wb_rect(button.origin.x - 3, button.origin.y + 8, 2.5f, button.size.height - 16),
              pose_colour(tools[i].tool));
  }
}

// ---- Drag ----

static void start_drag(handle_t handle)
{
  int layer = project.layer;
  drag.is_on = true;
  drag.has_moved = false;
  drag.handle = handle;
  drag.press = canvas_mouse();
  drag.pivot = pose_pivot(layer);
  drag.parent = parent_bone(layer);
  for (int type = 0; type < WB_KEYFRAME_TYPE_COUNT; type++)
  {
    drag.pose[type] = pose_get(layer, type);
    drag.combined[type] = movement_of(layer, type);
  }
  drag.last_angle = angle_at_mouse(drag.pivot);
  drag.turned = 0;
}

static void continue_drag(void)
{
  wb_point_t distance = minus(canvas_mouse(), drag.press);
  if (hypotf(distance.x, distance.y) * canvas_zoom() > 3) drag.has_moved = true;
  if (!drag.has_moved) return;
  if (project.mode == MODE_ANIMATE && project.animation[0] == '\0')
  {
    canvas_show_note("Make an animation first, in the timeline below");
    return;
  }
  if (wb_matrix_is_flat(&drag.parent))
  {
    canvas_show_note("Its parent is scaled to nothing");
    return;
  }
  // Straight up or across, on the screen.
  if (input.shift && fabsf(distance.x) > fabsf(distance.y))
    distance.y = 0;
  else if (input.shift)
    distance.x = 0;
  switch (project.tool)
  {
  case WB_KEYFRAME_TYPE_TRANSLATION:
    move(wb_matrix_untransform_direction(&drag.parent, distance));
    break;
  case WB_KEYFRAME_TYPE_ROTATION:
    rotate();
    break;
  case WB_KEYFRAME_TYPE_SCALE:
    scale();
    break;
  default:
    move_pivot(wb_matrix_untransform_direction(&drag.parent, distance));
    break;
  }
}

static void move(wb_point_t distance)
{
  wb_vertex_t start = drag.pose[WB_KEYFRAME_TYPE_TRANSLATION];
  // Quarters of a pixel, unless Alt is held.
  float steps = input.alt ? 100000 : project_pixels() * 4;
  wb_vertex_t to = wb_vertex_xy(start.x + roundf(distance.x * steps) / steps,
                                start.y + roundf(distance.y * steps) / steps);
  set(WB_KEYFRAME_TYPE_TRANSLATION, to);
  char note[48];
  wb_point_t pixels = project_distance_to_pixels(wb_point(to.x, to.y));
  snprintf(note, sizeof(note), "%.1f, %.1f", pixels.x, pixels.y);
  canvas_show_note(note);
}

static void rotate(void)
{
  // Add up small turns, so that it can go around more than once.
  float angle = angle_at_mouse(drag.pivot), change = angle - drag.last_angle;
  if (change > 180) change -= 360;
  if (change < -180) change += 360;
  drag.last_angle = angle;
  drag.turned += is_mirrored(&drag.parent) ? -change : change;
  float to = drag.pose[WB_KEYFRAME_TYPE_ROTATION].z + drag.turned;
  if (input.shift) to = roundf(to / 15) * 15;
  if (!input.shift && !input.alt) to = roundf(to);
  set(WB_KEYFRAME_TYPE_ROTATION, wb_vertex_z(to));
  char note[48];
  snprintf(note, sizeof(note), "%.*f°", input.alt ? 1 : 0, to);
  canvas_show_note(note);
}

static void scale(void)
{
  // Undo the layer's own turn, so that x and y are across and along the piece.
  float turn = -drag.combined[WB_KEYFRAME_TYPE_ROTATION].z * (float)M_PI / 180;
  wb_point_t ends[2] = {drag.press, canvas_mouse()}, reach[2];
  for (int i = 0; i < 2; i++)
  {
    wb_point_t from = wb_matrix_untransform_direction(&drag.parent, minus(ends[i], drag.pivot));
    reach[i] = wb_point(from.x * cosf(turn) - from.y * sinf(turn), from.x * sinf(turn) + from.y * cosf(turn));
  }
  float x = 1, y = 1, least = 4 / canvas_zoom();
  if (drag.handle == HANDLE_SIDE && fabsf(reach[0].x) > least) x = reach[1].x / reach[0].x;
  if (drag.handle == HANDLE_END && fabsf(reach[0].y) > least) y = reach[1].y / reach[0].y;
  if (drag.handle != HANDLE_SIDE && drag.handle != HANDLE_END)
    x = y = hypotf(reach[1].x, reach[1].y) / fmaxf(hypotf(reach[0].x, reach[0].y), least);
  wb_vertex_t start = drag.pose[WB_KEYFRAME_TYPE_SCALE];
  float steps = input.shift ? 10 : input.alt ? 1000 : 100;
  wb_vertex_t to = {
      .x = roundf(start.x * x * steps) / steps, .y = roundf(start.y * y * steps) / steps, .z = start.z};
  // A scale of nothing could not be dragged back.
  if (fabsf(to.x) < 0.01f) to.x = 0.01f;
  if (fabsf(to.y) < 0.01f) to.y = 0.01f;
  set(WB_KEYFRAME_TYPE_SCALE, to);
  char note[48];
  snprintf(note, sizeof(note), "%.0f%% × %.0f%%", to.x * 100, to.y * 100);
  canvas_show_note(note);
}

// Moves the pivot without moving the piece. pose_set does all of that for a layout.
//
// In an animation, the movement is T + C + A(p - C) for a point p,
// where A turns and scales. If T + C moves by d then C has to move by the reverse of A on d,
// and T takes up the difference.
static void move_pivot(wb_point_t distance)
{
  wb_matrix_t turn = wb_matrix_identity();
  wb_vertex_t nothing = wb_vertex_xy(0, 0);
  wb_matrix_transform(&turn, nothing, nothing, drag.combined[WB_KEYFRAME_TYPE_SCALE],
                      drag.combined[WB_KEYFRAME_TYPE_ROTATION]);
  if (wb_matrix_is_flat(&turn)) return;
  wb_point_t change = wb_matrix_untransform_direction(&turn, distance);
  wb_vertex_t centre = drag.pose[WB_KEYFRAME_TYPE_PIVOT], place = drag.pose[WB_KEYFRAME_TYPE_TRANSLATION];
  set(WB_KEYFRAME_TYPE_PIVOT, wb_vertex_xy(centre.x + change.x, centre.y + change.y));
  if (project.mode != MODE_ANIMATE) return;
  wb_point_t made_up = minus(distance, change);
  bool has_turned = fabsf(made_up.x) + fabsf(made_up.y) > 1e-6f;
  if (has_turned ||
      keys_find(project.animation, project.layer, WB_KEYFRAME_TYPE_TRANSLATION, project.time) >= 0)
    set(WB_KEYFRAME_TYPE_TRANSLATION, wb_vertex_xy(place.x + made_up.x, place.y + made_up.y));
}

void pose_nudge(float x, float y)
{
  if (project.layer == WB_NO_LAYER || (project.mode == MODE_ANIMATE && project.animation[0] == '\0')) return;
  // A layout only scales pictures.
  if (project.mode == MODE_LAYOUT && project.tool == WB_KEYFRAME_TYPE_SCALE && project_is_bone(project.layer))
    return;
  project.is_playing = false;
  pose_mesh(project.time);
  start_drag(HANDLE_PIECE);
  drag.is_on = false;
  if (wb_matrix_is_flat(&drag.parent)) return;
  wb_point_t distance =
      wb_matrix_untransform_direction(&drag.parent, wb_point(x / project_pixels(), y / project_pixels()));
  wb_vertex_t start = drag.pose[project.tool];
  switch (project.tool)
  {
  case WB_KEYFRAME_TYPE_TRANSLATION:
    set(project.tool, wb_vertex_xy(start.x + distance.x, start.y + distance.y));
    break;
  case WB_KEYFRAME_TYPE_ROTATION:
    set(project.tool, wb_vertex_z(start.z - x + y));
    break;
  case WB_KEYFRAME_TYPE_SCALE:
    set(project.tool, (wb_vertex_t){.x = start.x + x / 100, .y = start.y + y / 100, .z = start.z});
    break;
  default:
    move_pivot(distance);
    break;
  }
}

static void set(wb_keyframe_type_t type, wb_vertex_t value)
{
  // The other changes to a layout depend on how it was when the drag started.
  if (project.mode != MODE_ANIMATE) project_restart_change();
  pose_set(project.layer, type, (wb_vertex_t){.x = tidy(value.x), .y = tidy(value.y), .z = tidy(value.z)});
  project_changed("%s %s", movement_names[project.tool], project_layer_name(project.layer));
}

// ---- What is under the mouse ----

static handle_t handle_at_mouse(void)
{
  int layer = project.layer;
  if (layer == WB_NO_LAYER) return HANDLE_NONE;
  wb_point_t corners[4], screen[4];
  wb_sprite_get_outline(project.sprite, layer, corners);
  for (int i = 0; i < 4; i++)
    screen[i] = canvas_to_screen(corners[i]);
  wb_point_t pivot = canvas_to_screen(pose_pivot(layer));
  float distance = distance_between(pivot, input.mouse);
  if (project.tool == WB_KEYFRAME_TYPE_SCALE)
  {
    if (project_is_bone(layer)) return HANDLE_NONE;
    for (int i = 0; i < 4; i++)
      if (distance_between(screen[i], input.mouse) < 11 * input.reach) return HANDLE_CORNER;
    for (int i = 0; i < 4; i++)
    {
      wb_point_t a = screen[around[i]], b = screen[around[(i + 1) % 4]];
      if (distance_between(wb_point((a.x + b.x) / 2, (a.y + b.y) / 2), input.mouse) < 10 * input.reach)
        return i % 2 == 0 ? HANDLE_END : HANDLE_SIDE;
    }
  }
  else if (project.tool == WB_KEYFRAME_TYPE_ROTATION)
  {
    if (fabsf(distance - POSE_RING_RADIUS) < 9 * input.reach) return HANDLE_RING;
  }
  else if (distance < 14 * input.reach)
  {
    return HANDLE_PIVOT;
  }
  bool hidden = wb_layer_is_hidden(wb_sprite_layer_at(project.sprite, layer));
  return !hidden && !project_is_bone(layer) && is_inside_corners(canvas_mouse(), corners) ? HANDLE_PIECE
                                                                                          : HANDLE_NONE;
}

// The one in front, or the next one behind the selected layer.
int pose_layer_at_mouse(bool behind)
{
  int count = wb_sprite_layer_count(project.sprite), front = WB_NO_LAYER, next = WB_NO_LAYER;
  float front_z = 0, next_z = 0, selected_z = 0;
  if (project.layer != WB_NO_LAYER) selected_z = movement_of(project.layer, WB_KEYFRAME_TYPE_Z).z;
  for (int i = 0; i < count; i++)
  {
    if (!is_visible_at_mouse(i)) continue;
    float z = movement_of(i, WB_KEYFRAME_TYPE_Z).z;
    // Later layers with the same z are drawn over earlier ones.
    if (front == WB_NO_LAYER || z >= front_z)
    {
      front = i;
      front_z = z;
    }
    bool is_behind = z < selected_z || (z == selected_z && i < project.layer);
    if (is_behind && (next == WB_NO_LAYER || z >= next_z))
    {
      next = i;
      next_z = z;
    }
  }
  return behind && next != WB_NO_LAYER ? next : front;
}

// Whether the layer can be seen there. Its empty parts cannot, and neither can a very faint one, such as
// a tint over the whole sprite.
static bool is_visible_at_mouse(int layer)
{
  const float faintest = 0.1f;
  if (wb_layer_is_hidden(wb_sprite_layer_at(project.sprite, layer)) || project_is_bone(layer)) return false;
  float alpha = movement_of(layer, WB_KEYFRAME_TYPE_ALPHA).x;
  if (alpha < faintest) return false;
  static const int triangles[2][3] = {{0, 1, 3}, {0, 3, 2}};
  wb_image_t image = wb_texture_get_image(project.texture);
  wb_point_t corners[4];
  wb_sprite_get_outline(project.sprite, layer, corners);
  for (int i = 0; i < 2; i++)
  {
    float weights[3];
    const int* triangle = triangles[i];
    if (!weigh_in_triangle(canvas_mouse(), corners[triangle[0]], corners[triangle[1]], corners[triangle[2]],
                           weights))
      continue;
    if (image.pixels == NULL) return true;
    wb_point_t place = {0, 0};
    for (int j = 0; j < 3; j++)
    {
      wb_uv_t uv = wb_layer_get_corner(wb_sprite_layer_at(project.sprite, layer), triangle[j]).uv;
      place = plus(place, wb_point(uv.u * weights[j], uv.v * weights[j]));
    }
    int x = place.x * image.width, y = (1 - place.y) * image.height;
    if (x < 0 || y < 0 || x >= image.width || y >= image.height) continue;
    if (image.pixels[(y * image.width + x) * 4 + 3] / 255.0f * alpha >= faintest) return true;
  }
  return false;
}

// ---- Helpers ----

static wb_matrix_t parent_bone(int layer)
{
  int parent = wb_layer_get_parent(wb_sprite_layer_at(project.sprite, layer));
  if (parent == WB_NO_LAYER) return wb_matrix_identity();
  return *wb_layer_get_matrix(wb_sprite_layer_at(project.sprite, parent));
}

static wb_vertex_t movement_of(int layer, wb_keyframe_type_t type)
{
  return wb_layer_get_movement(wb_sprite_layer_at(project.sprite, layer), type);
}

wb_point_t pose_pivot(int layer)
{
  wb_vertex_t centre = movement_of(layer, WB_KEYFRAME_TYPE_PIVOT);
  return move_by_bone(wb_layer_get_matrix(wb_sprite_layer_at(project.sprite, layer)),
                      wb_point(centre.x, centre.y));
}

static float angle_at_mouse(wb_point_t pivot)
{
  wb_point_t from = minus(canvas_mouse(), pivot);
  return atan2f(from.y, from.x) * 180 / (float)M_PI;
}
