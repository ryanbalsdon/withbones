// Plain shapes, added to a mesh that is drawn without a texture.

#ifndef Viewer_shapes_h
#define Viewer_shapes_h

#include "WithBones_Sprite_Mesh.h"

typedef struct { float rgba[4]; } Colour;
// From a web colour such as 0xFF7561.
Colour colourFrom(unsigned hex, float alpha);

void addEllipse(WithBones_Sprite_Mesh* mesh, WithBones_Point centre, float radiusX, float radiusY, Colour middle, Colour edge);
void addRoundedRect(WithBones_Sprite_Mesh* mesh, WithBones_Rect rect, float radius, Colour colour);
// A band around the outside of a rounded rectangle.
void addFrame(WithBones_Sprite_Mesh* mesh, WithBones_Rect rect, float radius, float width, Colour colour);

#endif
