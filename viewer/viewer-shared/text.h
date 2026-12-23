// The viewers' text. Each style is baked at the size it has on screen, so it
// stays sharp, and again only when that size changes.

#ifndef Viewer_text_h
#define Viewer_text_h

#include "WithBones_Font.h"

typedef enum { TEXT_TITLE, TEXT_LABEL, TEXT_CLOCK, TEXT_STYLE_COUNT } TextStyle;

// The TrueType file is borrowed for as long as text is used.
bool loadText(const void* ttf);
// Height is in scene units.
void setTextSize(TextStyle style, float height, float pixelsPerUnit);
float textHeight(TextStyle style);

float textWidth(TextStyle style, const char* text);
// Returns the width. The baseline starts at the left.
float addText(TextStyle style, WithBones_Sprite_Mesh* mesh, const char* text, WithBones_Point baseline, const float colour[4]);

WithBones_Image textImage(TextStyle style);
// Goes up whenever the image is baked again.
int textVersion(TextStyle style);

#endif
