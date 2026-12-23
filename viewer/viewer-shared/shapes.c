#include "shapes.h"
#include <math.h>
#include <string.h>

Colour colourFrom(unsigned hex, float alpha) {
    return (Colour){{(hex >> 16 & 255) / 255.0f, (hex >> 8 & 255) / 255.0f, (hex & 255) / 255.0f, alpha}};
}

static void addTriangle(WithBones_Sprite_Mesh* mesh, const WithBones_Point points[3], const Colour colours[3]) {
    float positions[9] = {0}, coordinates[6] = {0}, rgba[12];
    for (int i = 0; i < 3; ++i) {
        positions[3 * i] = points[i].x;
        positions[3 * i + 1] = points[i].y;
        memcpy(rgba + 4 * i, colours[i].rgba, sizeof(colours[i].rgba));
    }
    WithBones_Sprite_Mesh_addVertices(mesh, positions, coordinates, rgba, 3);
}

void addEllipse(WithBones_Sprite_Mesh* mesh, WithBones_Point centre, float radiusX, float radiusY, Colour middle, Colour edge) {
    enum { SIDES = 64 };
    WithBones_Point previous = {centre.x + radiusX, centre.y};
    for (int i = 1; i <= SIDES; ++i) {
        float angle = 2 * (float)M_PI * i / SIDES;
        WithBones_Point next = {centre.x + radiusX * cosf(angle), centre.y + radiusY * sinf(angle)};
        addTriangle(mesh, (WithBones_Point[]){centre, previous, next}, (Colour[]){middle, edge, edge});
        previous = next;
    }
}

enum { CORNER_STEPS = 8, OUTLINE = 4 * (CORNER_STEPS + 1) };

// A point on the edge of a rounded rectangle, or further out along the same corner.
static WithBones_Point outline(WithBones_Rect rect, float radius, float outwards, int index) {
    index %= OUTLINE;
    int corner = index / (CORNER_STEPS + 1);
    float angle = (corner + (float)(index % (CORNER_STEPS + 1)) / CORNER_STEPS) * (float)M_PI / 2;
    bool right = corner == 0 || corner == 3, top = corner < 2;
    return WithBones_Point_Make(
        rect.origin.x + (right ? rect.size.width - radius : radius) + (radius + outwards) * cosf(angle),
        rect.origin.y + (top ? rect.size.height - radius : radius) + (radius + outwards) * sinf(angle));
}

void addRoundedRect(WithBones_Sprite_Mesh* mesh, WithBones_Rect rect, float radius, Colour colour) {
    WithBones_Point centre = {rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2};
    for (int i = 0; i < OUTLINE; ++i)
        addTriangle(mesh, (WithBones_Point[]){centre, outline(rect, radius, 0, i), outline(rect, radius, 0, i + 1)},
                    (Colour[]){colour, colour, colour});
}

void addFrame(WithBones_Sprite_Mesh* mesh, WithBones_Rect rect, float radius, float width, Colour colour) {
    const Colour colours[] = {colour, colour, colour};
    for (int i = 0; i < OUTLINE; ++i) {
        WithBones_Point a = outline(rect, radius, 0, i), b = outline(rect, radius, 0, i + 1);
        WithBones_Point c = outline(rect, radius, width, i), d = outline(rect, radius, width, i + 1);
        addTriangle(mesh, (WithBones_Point[]){a, c, b}, colours);
        addTriangle(mesh, (WithBones_Point[]){b, c, d}, colours);
    }
}
