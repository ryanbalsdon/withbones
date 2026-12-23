/*
 *    Copyright 2026 Ryan Balsdon
 *
 *    This file is part of the WithBones libraries.
 *
 *    WithBones is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation, either version 3 of the License, or
 *    (at your option) any later version.
 *
 *    WithBones is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with WithBones.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "WithBones_Font.h"
#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <string.h>

// ---- Memory ----
//
// The font, its letters and its image fill the caller's memory from the start.
// What is left is scratch space for stb_truetype while it draws each letter.

typedef struct {
    unsigned char *next, *end;
    // stb does not check every allocation, so running out jumps back to bake.
    jmp_buf ranOut;
} Arena;

static void* take(Arena* arena, size_t size) {
    const size_t alignment = 16;
    size_t padding = -(uintptr_t)arena->next % alignment;
    size_t available = (size_t)(arena->end - arena->next);
    if (padding > available || size > available - padding) longjmp(arena->ranOut, 1);
    void* memory = arena->next + padding;
    arena->next += padding + size;
    return memory;
}

// Scratch space is given back after each letter, all at once.
#define STBTT_malloc(size, arena) take(arena, size)
#define STBTT_free(memory, arena) ((void)(memory), (void)(arena))
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../vendor/stb/stb_truetype.h"
#pragma GCC diagnostic pop

// ---- Letters ----

typedef struct {
    uint32_t character;
    int glyph;          // the font's own number for its shape
    float advance;      // from this letter to the next, in pixels
    int left, top;      // of its box from the baseline, in pixels with y down
    int width, height;  // zero for a space
    int x, y;           // of its box in the image
} Letter;

struct WithBones_Font {
    stbtt_fontinfo info;
    float bakedHeight, scale;
    WithBones_Image image;
    int count;
    Letter letters[];   // sorted by character
};

// Reads one UTF-8 character and moves past it. Bytes that are not UTF-8 become
// the replacement character, one at a time.
static uint32_t nextCharacter(const char** text) {
    const unsigned char* bytes = (const unsigned char*)*text;
    const uint32_t smallest[] = {0, 0x80, 0x800, 0x10000};
    int extra = bytes[0] < 0x80 ? 0 : bytes[0] >> 5 == 6 ? 1 : bytes[0] >> 4 == 14 ? 2 : bytes[0] >> 3 == 30 ? 3 : -1;
    uint32_t character = extra <= 0 ? bytes[0] : bytes[0] & (0x3F >> extra);
    // The terminator is not a continuation byte, so this never reads past it.
    for (int i = 1; i <= extra; ++i) {
        if (bytes[i] >> 6 != 2) { extra = -1; break; }
        character = character << 6 | (bytes[i] & 0x3F);
    }
    if (extra < 0 || character < smallest[extra] || character > 0x10FFFF || character >> 11 == 0x1B) {
        ++*text;
        return 0xFFFD;
    }
    *text += extra + 1;
    return character;
}

// Where the character is, or where it belongs if it is missing.
static int positionOf(const Letter* letters, int count, uint32_t character) {
    int low = 0, high = count;
    while (low < high) {
        int middle = (low + high) / 2;
        if (letters[middle].character < character) low = middle + 1;
        else high = middle;
    }
    return low;
}

static const Letter* findLetter(const WithBones_Font* self, uint32_t character) {
    int position = positionOf(self->letters, self->count, character);
    bool found = position < self->count && self->letters[position].character == character;
    return found ? &self->letters[position] : NULL;
}

// ---- Baking ----

// A clear border keeps neighbours apart and the edges smooth when text is turned.
enum { BORDER = 1 };

static void addLetter(WithBones_Font* self, Arena* arena, uint32_t character) {
    int position = positionOf(self->letters, self->count, character);
    if (position < self->count && self->letters[position].character == character) return;

    // The list is the last thing in the arena, so it can grow in place.
    Letter* letters = self->letters;
    if ((size_t)(arena->end - (unsigned char*)(letters + self->count)) < sizeof(Letter)) longjmp(arena->ranOut, 1);
    memmove(letters + position + 1, letters + position, (self->count - position) * sizeof(Letter));
    arena->next = (unsigned char*)(letters + ++self->count);

    Letter letter = {.character = character, .glyph = stbtt_FindGlyphIndex(&self->info, (int)character)};
    int advance, bearing, right, bottom;
    stbtt_GetGlyphHMetrics(&self->info, letter.glyph, &advance, &bearing);
    letter.advance = advance * self->scale;
    stbtt_GetGlyphBitmapBox(&self->info, letter.glyph, self->scale, self->scale, &letter.left, &letter.top, &right, &bottom);
    if (right > letter.left && bottom > letter.top) {
        letter.left -= BORDER;
        letter.top -= BORDER;
        letter.width = right + BORDER - letter.left;
        letter.height = bottom + BORDER - letter.top;
    }
    letters[position] = letter;
}

// Sets the letters out in rows, in an image that is roughly square.
static void arrangeLetters(WithBones_Font* self) {
    float area = 0;
    int width = 1;
    for (int i = 0; i < self->count; ++i) {
        area += (float)self->letters[i].width * self->letters[i].height;
        if (self->letters[i].width > width) width = self->letters[i].width;
    }
    if (sqrtf(area) > width) width = (int)ceilf(sqrtf(area));

    int x = 0, y = 0, rowHeight = 1;
    for (int i = 0; i < self->count; ++i) {
        Letter* letter = &self->letters[i];
        if (x + letter->width > width) {
            x = 0;
            y += rowHeight;
            rowHeight = 1;
        }
        letter->x = x;
        letter->y = y;
        x += letter->width;
        if (letter->height > rowHeight) rowHeight = letter->height;
    }
    self->image.width = width;
    self->image.height = y + rowHeight;
}

static void drawLetter(const WithBones_Font* self, const Letter* letter, unsigned char* pixels, Arena* arena) {
    if (!letter->width) return;
    int width = letter->width - 2 * BORDER, height = letter->height - 2 * BORDER;
    unsigned char* coverage = take(arena, (size_t)width * height);
    stbtt_MakeGlyphBitmap(&self->info, coverage, width, height, width, self->scale, self->scale, letter->glyph);
    for (int y = 0; y < height; ++y) {
        size_t row = (size_t)(letter->y + BORDER + y) * self->image.width + letter->x + BORDER;
        for (int x = 0; x < width; ++x) pixels[4 * (row + x) + 3] = coverage[y * width + x];
    }
}

WithBones_Font* WithBones_Font_bake(void* memory, size_t size, const void* ttf, float height, const char* characters) {
    if (!memory || !ttf || !(height > 0 && height <= 4096)) return NULL;
    Arena arena = {.next = memory, .end = (unsigned char*)memory + size};
    if (setjmp(arena.ranOut)) return NULL;

    WithBones_Font* self = take(&arena, sizeof(*self));
    memset(self, 0, sizeof(*self));
    int start = stbtt_GetFontOffsetForIndex(ttf, 0);
    if (start < 0 || !stbtt_InitFont(&self->info, ttf, start)) return NULL;
    self->info.userdata = &arena;
    self->bakedHeight = height;
    self->scale = stbtt_ScaleForPixelHeight(&self->info, height);

    if (characters) while (*characters) addLetter(self, &arena, nextCharacter(&characters));
    else for (uint32_t character = ' '; character <= '~'; ++character) addLetter(self, &arena, character);
    arrangeLetters(self);

    // White everywhere, so that clear pixels do not darken the edges.
    size_t bytes = (size_t)self->image.width * self->image.height * 4;
    unsigned char* pixels = take(&arena, bytes);
    for (size_t i = 0; i < bytes; ++i) pixels[i] = i % 4 == 3 ? 0 : 255;
    self->image.pixels = pixels;

    unsigned char* const scratch = arena.next;
    for (int i = 0; i < self->count; ++i) {
        drawLetter(self, &self->letters[i], pixels, &arena);
        arena.next = scratch;
    }
    self->info.userdata = NULL;
    return self;
}

WithBones_Image WithBones_Font_getImage(const WithBones_Font* self) {
    return self->image;
}

// ---- Text ----

// Steps to the next letter that was baked, or returns NULL at the end. The pen
// starts at zero and moves to where the letter goes, in baked pixels.
static const Letter* nextLetter(const WithBones_Font* self, const char** text, const Letter* previous, float* pen) {
    while (**text) {
        const Letter* letter = findLetter(self, nextCharacter(text));
        if (!letter) continue;
        if (previous)
            *pen += previous->advance + self->scale * stbtt_GetGlyphKernAdvance(&self->info, previous->glyph, letter->glyph);
        return letter;
    }
    if (previous) *pen += previous->advance;
    return NULL;
}

float WithBones_Font_textWidth(const WithBones_Font* self, const char* text, float height) {
    float pen = 0;
    const Letter* letter = NULL;
    while ((letter = nextLetter(self, &text, letter, &pen))) {}
    return pen * height / self->bakedHeight;
}

float WithBones_Font_addText(const WithBones_Font* self, WithBones_Sprite_Mesh* mesh, const char* text, float height,
                             WithBones_Point baseline, const float colour[4], const WithBones_2DGL_Matrix* placement) {
    // Two triangles, as columns and rows of the letter's box from its top left.
    static const int corners[6][2] = {{0, 1}, {1, 1}, {0, 0}, {0, 0}, {1, 1}, {1, 0}};
    const float size = height / self->bakedHeight;
    const WithBones_2DGL_Matrix matrix = placement ? *placement : WithBones_2DGL_Matrix_Identity();
    WithBones_Sprite_Mesh_increaseCapacityTo(mesh, WithBones_Sprite_Mesh_vertexCount(mesh) + 6 * (int)strlen(text));

    float pen = 0;
    const Letter* letter = NULL;
    while ((letter = nextLetter(self, &text, letter, &pen))) {
        if (!letter->width) continue;
        float positions[6][3], coordinates[6][2], colours[6][4];
        for (int i = 0; i < 6; ++i) {
            int across = corners[i][0] * letter->width, down = corners[i][1] * letter->height;
            WithBones_2DGL_Vertex corner = WithBones_2DGL_Vertex_XYMake(
                baseline.x + (pen + letter->left + across) * size,
                baseline.y - (letter->top + down) * size);
            WithBones_2DGL_Matrix_transformVertex(&matrix, &corner);
            memcpy(positions[i], corner.data, sizeof(positions[i]));
            coordinates[i][0] = (float)(letter->x + across) / self->image.width;
            coordinates[i][1] = (float)(letter->y + down) / self->image.height;
            memcpy(colours[i], colour, sizeof(colours[i]));
        }
        WithBones_Sprite_Mesh_addVertices(mesh, positions[0], coordinates[0], colours[0], 6);
    }
    return pen * size;
}
