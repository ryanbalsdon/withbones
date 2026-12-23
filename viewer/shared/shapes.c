#include "shapes.h"
#include <math.h>
#include <string.h>

colour_t colour_from(unsigned hex, float alpha) {
    return (colour_t){{(hex >> 16 & 255) / 255.0f, (hex >> 8 & 255) / 255.0f, (hex & 255) / 255.0f, alpha}};
}

static void add_triangle(wb_mesh_t* mesh, const wb_point_t points[3], const colour_t colours[3]) {
    float positions[9] = {0}, coordinates[6] = {0}, rgba[12];
    for (int i = 0; i < 3; ++i) {
        positions[3 * i] = points[i].x;
        positions[3 * i + 1] = points[i].y;
        memcpy(rgba + 4 * i, colours[i].rgba, sizeof(colours[i].rgba));
    }
    wb_mesh_add_vertices(mesh, positions, coordinates, rgba, 3);
}

void add_ellipse(wb_mesh_t* mesh, wb_point_t centre, float radius_x, float radius_y, colour_t middle, colour_t edge) {
    enum { SIDES = 64 };
    wb_point_t previous = {centre.x + radius_x, centre.y};
    for (int i = 1; i <= SIDES; ++i) {
        float angle = 2 * (float)M_PI * i / SIDES;
        wb_point_t next = {centre.x + radius_x * cosf(angle), centre.y + radius_y * sinf(angle)};
        add_triangle(mesh, (wb_point_t[]){centre, previous, next}, (colour_t[]){middle, edge, edge});
        previous = next;
    }
}

enum { CORNER_STEPS = 8, OUTLINE = 4 * (CORNER_STEPS + 1) };

// A point on the edge of a rounded rectangle, or further out along the same corner.
static wb_point_t outline(wb_rect_t rect, float radius, float outwards, int index) {
    index %= OUTLINE;
    int corner = index / (CORNER_STEPS + 1);
    float angle = (corner + (float)(index % (CORNER_STEPS + 1)) / CORNER_STEPS) * (float)M_PI / 2;
    bool right = corner == 0 || corner == 3, top = corner < 2;
    return wb_point(
        rect.origin.x + (right ? rect.size.width - radius : radius) + (radius + outwards) * cosf(angle),
        rect.origin.y + (top ? rect.size.height - radius : radius) + (radius + outwards) * sinf(angle));
}

void add_rounded_rect(wb_mesh_t* mesh, wb_rect_t rect, float radius, colour_t colour) {
    wb_point_t centre = {rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2};
    for (int i = 0; i < OUTLINE; ++i)
        add_triangle(mesh, (wb_point_t[]){centre, outline(rect, radius, 0, i), outline(rect, radius, 0, i + 1)},
                     (colour_t[]){colour, colour, colour});
}

void add_frame(wb_mesh_t* mesh, wb_rect_t rect, float radius, float width, colour_t colour) {
    const colour_t colours[] = {colour, colour, colour};
    for (int i = 0; i < OUTLINE; ++i) {
        wb_point_t a = outline(rect, radius, 0, i), b = outline(rect, radius, 0, i + 1);
        wb_point_t c = outline(rect, radius, width, i), d = outline(rect, radius, width, i + 1);
        add_triangle(mesh, (wb_point_t[]){a, c, b}, colours);
        add_triangle(mesh, (wb_point_t[]){b, c, d}, colours);
    }
}
