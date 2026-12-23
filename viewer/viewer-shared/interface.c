#include "interface.h"
#include "shapes.h"
#include "text.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// ---- State ----

static int clip;
static float clipTime, duration;    // the clock has no duration, because it never ends
static bool playing;
static const char* rendererName;
static WithBones_Sprite_Mesh *backdrop, *panels, *title, *labels;

static void startClip(int index) {
    clip = index;
    duration = selectClip(index);
    clipTime = 0;
    playing = true;
}

static void pauseAt(float newTime) {
    playing = false;
    clipTime = fmaxf(duration > 0 ? fminf(newTime, duration) : newTime, 0);
}

// ---- Buttons ----

// The first ones choose a clip.
enum { BUTTON_EXPLODE = CLIP_COUNT, BUTTON_RAIN, BUTTON_PLAY, BUTTON_COUNT };

static const char* buttonLabel(int button) {
    static const char* const names[] = {"Walk", "Jump", "Run", "Clock", "Explode", "Rain"};
    if (button == BUTTON_PLAY) return playing ? "Pause" : "Play";
    return names[button];
}

static bool isButtonOn(int button) {
    return button == clip || (button == BUTTON_RAIN && isRaining());
}

static void pushButton(int button) {
    if (button < CLIP_COUNT) startClip(button);
    if (button == BUTTON_EXPLODE) explode(clipTime);
    if (button == BUTTON_RAIN) toggleRain();
    if (button == BUTTON_PLAY) playing = !playing;
}

// ---- Layout ----
//
// The scene is always SCENE_WIDTH units wide. Controls keep the same size in points,
// so on a small screen they cover more units and wrap onto more rows.

static const float margin = 16, headerHeight = 48, gap = 12, rowGap = 8;
static const float buttonHeight = 40, timelineHeight = 28, titlePoints = 34, labelPoints = 19;
static const float widestScene = 1200;

static struct {
    float width, height, pixelsPerPoint;
    float unit;                 // scene units in one point
    WithBones_Rect visible;
    WithBones_Rect buttons[BUTTON_COUNT];
    WithBones_Rect timeline;    // the part that takes clicks
} layout;

static WithBones_Rect stage(void) { return WithBones_Rect_Make(0, 0, SCENE_WIDTH, SCENE_HEIGHT); }

// Text is measured in units, so its size has to be set first.
static void setUnit(float sceneWidth) {
    layout.unit = SCENE_WIDTH / sceneWidth;
    float pixelsPerUnit = layout.pixelsPerPoint / layout.unit;
    setTextSize(TEXT_TITLE, titlePoints * layout.unit, pixelsPerUnit);
    setTextSize(TEXT_LABEL, labelPoints * layout.unit, pixelsPerUnit);
    setTextSize(TEXT_CLOCK, SCENE_CLOCK_HEIGHT, pixelsPerUnit);
}

// Fills rows from the left, with the play button at the far right. Returns how many.
static int placeButtons(void) {
    const float u = layout.unit, padding = (SCENE_WIDTH / u < 440 ? 10 : 16) * u;
    float x = 0;
    int rows = 1;
    for (int i = 0; i < BUTTON_COUNT; ++i) {
        // Wide enough for either label, so the button does not change size.
        float width = 2 * padding + textWidth(TEXT_LABEL, i == BUTTON_PLAY ? "Pause" : buttonLabel(i));
        if (x + width > SCENE_WIDTH && x > 0) {
            x = 0;
            ++rows;
        }
        float left = i == BUTTON_PLAY ? SCENE_WIDTH - width : x;
        float bottom = -gap * u - rows * buttonHeight * u - (rows - 1) * rowGap * u;
        layout.buttons[i] = WithBones_Rect_Make(left, bottom, width, buttonHeight * u);
        x += width + rowGap * u;
    }
    return rows;
}

void resizeInterface(float width, float height, float pixelsPerPoint) {
    if (width == layout.width && height == layout.height && pixelsPerPoint == layout.pixelsPerPoint) return;
    if (!(width > 0 && height > 0 && pixelsPerPoint > 0)) return;
    layout.width = width;
    layout.height = height;
    layout.pixelsPerPoint = pixelsPerPoint;

    // A narrower scene can need another row of buttons, so settle in a few steps.
    float sceneWidth = fmaxf(fminf(width - 2 * margin, widestScene), 100), controls = 0, total = 0;
    for (int attempt = 0; attempt < 4; ++attempt) {
        setUnit(sceneWidth);
        controls = gap + placeButtons() * (buttonHeight + rowGap) - rowGap + gap + timelineHeight;
        total = headerHeight + sceneWidth * SCENE_HEIGHT / SCENE_WIDTH + controls;
        float spare = height - 2 * margin - total;
        if (spare >= -0.5f) break;
        sceneWidth = fmaxf(sceneWidth + spare * SCENE_WIDTH / SCENE_HEIGHT, 100);
    }

    const float u = layout.unit;
    layout.timeline = WithBones_Rect_Make(0, -controls * u, SCENE_WIDTH - textWidth(TEXT_LABEL, "0.00 / 0.00 s ") - 2 * gap * u,
                                          timelineHeight * u);
    layout.visible = WithBones_Rect_Make((SCENE_WIDTH - width * u) / 2, -controls * u - (height - total) / 2 * u, width * u, height * u);
}

WithBones_Rect visibleRect(void) { return layout.visible; }

// ---- Input ----

enum { NOTHING = -1, TIMELINE = BUTTON_COUNT };
static int hovered = NOTHING, held = NOTHING;

static bool contains(WithBones_Rect rect, WithBones_Point point) {
    return point.x >= rect.origin.x && point.x < rect.origin.x + rect.size.width &&
           point.y >= rect.origin.y && point.y < rect.origin.y + rect.size.height;
}

static WithBones_Point pointInScene(float x, float y) {
    return WithBones_Point_Make(layout.visible.origin.x + x * layout.unit,
                                layout.visible.origin.y + layout.visible.size.height - y * layout.unit);
}

static int controlAt(WithBones_Point point) {
    for (int i = 0; i < BUTTON_COUNT; ++i)
        if (contains(layout.buttons[i], point)) return i;
    return duration > 0 && contains(layout.timeline, point) ? TIMELINE : NOTHING;
}

void movePointer(float x, float y) {
    WithBones_Point point = pointInScene(x, y);
    hovered = controlAt(point);
    if (held == TIMELINE) pauseAt(point.x / layout.timeline.size.width * duration);
}

void pressPointer(float x, float y) {
    held = controlAt(pointInScene(x, y));
    movePointer(x, y);
}

void releasePointer(float x, float y) {
    movePointer(x, y);
    int released = held;
    held = NOTHING;
    if (released >= 0 && released < BUTTON_COUNT && released == hovered) pushButton(released);
}

void forgetPointer(void) { hovered = held = NOTHING; }
bool isPointerOnControl(void) { return hovered != NOTHING || held == TIMELINE; }

void pressKey(char key) {
    const float step = 1 / 60.0f;
    if (key >= '1' && key < '1' + CLIP_COUNT) pushButton(key - '1');
    if (key == 'X') pushButton(BUTTON_EXPLODE);
    if (key == 'R') pushButton(BUTTON_RAIN);
    if (key == ' ') pushButton(BUTTON_PLAY);
    if (key == '<') pauseAt(clipTime - step);
    if (key == '>') pauseAt(clipTime + step);
}

// ---- Drawing ----

static Colour page, light, red;

static void addLabel(const char* text, float x, float middle, Colour colour) {
    // Letters without tails look centred when the baseline is this far below.
    addText(TEXT_LABEL, labels, text, WithBones_Point_Make(x, middle - 0.3f * textHeight(TEXT_LABEL)), colour.rgba);
}

static void buildBackdrop(void) {
    const WithBones_Point centre = {SCENE_WIDTH / 2, SCENE_HEIGHT / 2};
    const Colour shadow = colourFrom(0x000000, 0.267f);
    // Just large enough for the ellipse to reach the corners of the scene.
    addEllipse(backdrop, centre, SCENE_WIDTH * 0.71f, SCENE_HEIGHT * 0.71f, colourFrom(0x303B3F, 1), colourFrom(0x1C2428, 1));
    if (shadowRadius() > 0)
        addEllipse(backdrop, WithBones_Point_Make(SCENE_WIDTH / 2, SCENE_GROUND), shadowRadius(), 18, shadow, shadow);
}

// Covers whatever flew out of the scene.
static void buildSurround(void) {
    const float u = layout.unit, everywhere = layout.visible.size.width + layout.visible.size.height;
    addFrame(panels, stage(), 14 * u, everywhere, page);
    addFrame(panels, stage(), 14 * u, u, colourFrom(0x374043, 1));
}

static void buildHeader(void) {
    const float middle = SCENE_HEIGHT + headerHeight / 2 * layout.unit;
    WithBones_Point pen = {0, middle - 0.3f * textHeight(TEXT_TITLE)};
    pen.x += addText(TEXT_TITLE, title, "With", pen, light.rgba);
    addText(TEXT_TITLE, title, "Bones", pen, red.rgba);
    addLabel(rendererName, SCENE_WIDTH - textWidth(TEXT_LABEL, rendererName), middle, colourFrom(0xAAB7B7, 1));
}

static void buildButtons(void) {
    for (int i = 0; i < BUTTON_COUNT; ++i) {
        const WithBones_Rect rect = layout.buttons[i];
        const bool on = isButtonOn(i), pressed = held == i && hovered == i;
        unsigned fill = on ? 0xFF826D : pressed ? 0x55646A : hovered == i ? 0x404C50 : 0x273033;
        if (on && pressed) fill = 0xD96A58;
        addFrame(panels, rect, 9 * layout.unit, layout.unit, colourFrom(on ? fill : 0x374043, 1));
        addRoundedRect(panels, rect, 9 * layout.unit, colourFrom(fill, 1));
        const char* label = buttonLabel(i);
        addLabel(label, rect.origin.x + (rect.size.width - textWidth(TEXT_LABEL, label)) / 2,
                 rect.origin.y + rect.size.height / 2, on ? colourFrom(0x251711, 1) : light);
    }
}

static void buildTimeline(void) {
    if (duration <= 0) return;
    const WithBones_Rect area = layout.timeline;
    const float u = layout.unit, middle = area.origin.y + area.size.height / 2, now = area.size.width * clipTime / duration;
    addRoundedRect(panels, WithBones_Rect_Make(0, middle - 3 * u, area.size.width, 6 * u), 3 * u, colourFrom(0x4A565A, 1));
    addRoundedRect(panels, WithBones_Rect_Make(0, middle - 3 * u, fmaxf(now, 6 * u), 6 * u), 3 * u, colourFrom(0xFF826D, 1));
    const Colour knob = colourFrom(held == TIMELINE || hovered == TIMELINE ? 0xFFA08F : 0xFF826D, 1);
    addEllipse(panels, WithBones_Point_Make(now, middle), 8 * u, 8 * u, knob, knob);

    char text[32];
    snprintf(text, sizeof(text), "%.2f / %.2f s", clipTime, duration);
    addLabel(text, SCENE_WIDTH - textWidth(TEXT_LABEL, text), middle, colourFrom(0xAAB7B7, 1));
}

int buildPictures(Picture pictures[MAX_PICTURES]) {
    page = colourFrom(0x111516, 1);
    light = colourFrom(0xF7F3EA, 1);
    red = colourFrom(0xFF7561, 1);
    WithBones_Sprite_Mesh* const meshes[] = {backdrop, panels, title, labels};
    for (int i = 0; i < 4; ++i) WithBones_Sprite_Mesh_beginCompiling(meshes[i]);
    buildBackdrop();
    buildSurround();
    buildHeader();
    buildButtons();
    buildTimeline();
    for (int i = 0; i < 4; ++i) WithBones_Sprite_Mesh_endCompiling(meshes[i]);

    int count = 0;
    pictures[count++] = (Picture){.mesh = backdrop};
    if (!isExploding())
        pictures[count++] = (Picture){subjectAt(clipTime), subjectLowerLeft(), isClock() ? IMAGE_CLOCK : IMAGE_SKIN};
    pictures[count++] = (Picture){.mesh = WithBones_ParticleBlaster_renderToMesh(sceneDebris()), .image = IMAGE_DOT};
    pictures[count++] = (Picture){.mesh = WithBones_ParticleBlaster_renderToMesh(sceneRain()), .image = IMAGE_DOT};
    pictures[count++] = (Picture){.mesh = panels};
    pictures[count++] = (Picture){.mesh = title, .image = IMAGE_TITLE};
    pictures[count++] = (Picture){.mesh = labels, .image = IMAGE_LABEL};
    return count;
}

WithBones_Image imagePixels(ImageName image) {
    return image >= IMAGE_TITLE ? textImage(image - IMAGE_TITLE) : (WithBones_Image){0};
}
int imageVersion(ImageName image) { return image >= IMAGE_TITLE ? textVersion(image - IMAGE_TITLE) : 0; }

// ---- Running ----

bool startInterface(const char* json, const void* ttf, const char* renderer) {
    stopInterface();
    rendererName = renderer;
    WithBones_Sprite_Mesh** const meshes[] = {&backdrop, &panels, &title, &labels};
    for (int i = 0; i < 4; ++i)
        if (!(*meshes[i] = WithBones_Sprite_Mesh_alloc())) return false;
    if (!loadText(ttf) || !loadScene(json)) return false;
    startClip(0);
    resizeInterface(1000, 860, 1);
    return true;
}

void stopInterface(void) {
    WithBones_Sprite_Mesh** const meshes[] = {&backdrop, &panels, &title, &labels};
    for (int i = 0; i < 4; ++i)
        if (*meshes[i]) *meshes[i] = WithBones_Sprite_Mesh_free(*meshes[i]);
    freeScene();
    memset(&layout, 0, sizeof(layout));
    forgetPointer();
}

void advanceInterface(float delta) {
    // Skip ahead no further than this if the window was hidden.
    delta = fminf(fmaxf(delta, 0), 0.1f);
    if (playing) clipTime = duration > 0 ? fmodf(clipTime + delta, duration) : clipTime + delta;
    advanceEffects(clipTime, delta);
}
