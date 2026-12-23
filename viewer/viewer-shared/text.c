#include "text.h"
#include <math.h>

// Room for each style's characters at its largest size, by the rule in WithBones_Font.h.
#define FONT_MEMORY(characters, pixels) ((characters) * 3 * (pixels) * (pixels) + 256 * 1024)
enum { TITLE_PIXELS = 160, LABEL_PIXELS = 72, CLOCK_PIXELS = 400 };
static unsigned char titleMemory[FONT_MEMORY(9, TITLE_PIXELS)];
static unsigned char labelMemory[FONT_MEMORY(95, LABEL_PIXELS)];
static unsigned char clockMemory[FONT_MEMORY(12, CLOCK_PIXELS)];

static struct {
    const char* characters;     // NULL for all of ASCII
    unsigned char* memory;
    size_t memorySize;
    float largest;              // in pixels. Beyond this it is stretched.
    float height, pixels;
    WithBones_Font* font;
    int version;
} styles[TEXT_STYLE_COUNT] = {
    [TEXT_TITLE] = {"WithBones", titleMemory, sizeof(titleMemory), TITLE_PIXELS, 40, 40},
    [TEXT_LABEL] = {NULL, labelMemory, sizeof(labelMemory), LABEL_PIXELS, 20, 20},
    [TEXT_CLOCK] = {"0123456789:.", clockMemory, sizeof(clockMemory), CLOCK_PIXELS, 250, 250},
};
static const void* file;

static void bake(TextStyle style) {
    styles[style].font = WithBones_Font_bake(styles[style].memory, styles[style].memorySize, file,
                                             styles[style].pixels, styles[style].characters);
    ++styles[style].version;
}

bool loadText(const void* ttf) {
    file = ttf;
    bool loaded = true;
    for (int style = 0; style < TEXT_STYLE_COUNT; ++style) {
        bake(style);
        loaded = loaded && styles[style].font;
    }
    return loaded;
}

void setTextSize(TextStyle style, float height, float pixelsPerUnit) {
    styles[style].height = height;
    float pixels = fminf(fmaxf(roundf(height * pixelsPerUnit), 6), styles[style].largest);
    if (pixels == styles[style].pixels) return;
    styles[style].pixels = pixels;
    bake(style);
}

float textHeight(TextStyle style) { return styles[style].height; }

float textWidth(TextStyle style, const char* text) {
    return WithBones_Font_textWidth(styles[style].font, text, styles[style].height);
}

float addText(TextStyle style, WithBones_Sprite_Mesh* mesh, const char* text, WithBones_Point baseline, const float colour[4]) {
    return WithBones_Font_addText(styles[style].font, mesh, text, styles[style].height, baseline, colour, NULL);
}

WithBones_Image textImage(TextStyle style) { return WithBones_Font_getImage(styles[style].font); }
int textVersion(TextStyle style) { return styles[style].version; }
