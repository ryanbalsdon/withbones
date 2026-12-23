// The red dinosaur in a native window, drawn by WithBones itself with OpenGL.
//
// Reading order: the callbacks at the top handle input, drawFrame draws the
// scene and main sets up the window. The scene itself is in viewer-shared/scene.c,
// shared with the web viewer.

#include <GLFW/glfw3.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include "../viewer-shared/scene.h"

enum { WIDTH = SCENE_WIDTH, HEIGHT = SCENE_HEIGHT };
static const float TIMELINE_LEFT = 60, TIMELINE_RIGHT = WIDTH - 60, TIMELINE_Y = 40;

static WithBones_Texture* dot;
static float clipTime, duration;
static bool playing = true, dragging;

static void startClip(int index) {
    duration = selectClip(index);
    clipTime = 0;
    playing = true;
}

// ---- Input ----

typedef struct { int x, y, width, height; } Viewport;

// The largest area of the window with the scene's proportions, centred.
static Viewport fitScene(int width, int height) {
    float scale = fminf((float)width / WIDTH, (float)height / HEIGHT);
    int w = (int)(WIDTH * scale), h = (int)(HEIGHT * scale);
    return (Viewport){(width - w) / 2, (height - h) / 2, w, h};
}

static WithBones_Point cursorInScene(GLFWwindow* window) {
    double x, y;
    int width, height;
    glfwGetCursorPos(window, &x, &y);
    glfwGetWindowSize(window, &width, &height);
    Viewport view = fitScene(width, height);
    if (!view.width || !view.height) return WithBones_Point_Make(0, 0);
    return WithBones_Point_Make((float)(x - view.x) * WIDTH / view.width,
                                HEIGHT - (float)(y - view.y) * HEIGHT / view.height);
}

static void onKey(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action == GLFW_RELEASE) return;
    const float step = 1 / 60.0f;
    switch (key) {
        case GLFW_KEY_1: startClip(0); break;
        case GLFW_KEY_2: startClip(1); break;
        case GLFW_KEY_3: startClip(2); break;
        case GLFW_KEY_X: explode(clipTime); break;
        case GLFW_KEY_R: toggleRain(); break;
        case GLFW_KEY_SPACE: playing = !playing; break;
        case GLFW_KEY_LEFT:  playing = false; clipTime = fmaxf(clipTime - step, 0); break;
        case GLFW_KEY_RIGHT: playing = false; clipTime = fminf(clipTime + step, duration); break;
        case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, true); break;
    }
}

static void onMouseButton(GLFWwindow* window, int button, int action, int mods) {
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    dragging = action == GLFW_PRESS && fabsf(cursorInScene(window).y - TIMELINE_Y) < 25;
}

static void dragTimeline(GLFWwindow* window) {
    float along = (cursorInScene(window).x - TIMELINE_LEFT) / (TIMELINE_RIGHT - TIMELINE_LEFT);
    playing = false;
    clipTime = fminf(fmaxf(along, 0), 1) * duration;
}

// ---- Drawing ----

typedef struct { float r, g, b, a; } Colour;

static void setColour(Colour c) {
    glColor4f(c.r * c.a, c.g * c.a, c.b * c.a, c.a);
}

static void drawEllipse(float x, float y, float radiusX, float radiusY, Colour centre, Colour edge) {
    const int sides = 64;
    glBegin(GL_TRIANGLE_FAN);
    setColour(centre);
    glVertex2f(x, y);
    setColour(edge);
    for (int i = 0; i <= sides; ++i) {
        float angle = 2 * (float)M_PI * i / sides;
        glVertex2f(x + radiusX * cosf(angle), y + radiusY * sinf(angle));
    }
    glEnd();
}

static void drawBar(float left, float right, float y, Colour colour) {
    setColour(colour);
    glRectf(left, y - 2, right, y + 2);
}

static void drawBackground(void) {
    const Colour middle = {0.188f, 0.231f, 0.247f, 1}, corner = {0.110f, 0.141f, 0.157f, 1};
    const Colour shadow = {0, 0, 0, 0.267f};
    // Just large enough for the ellipse to reach the corners of the scene.
    drawEllipse(WIDTH / 2, HEIGHT / 2, WIDTH * 0.71f, HEIGHT * 0.71f, middle, corner);
    drawEllipse(WIDTH / 2, SCENE_GROUND, clipScale() * 0.36f, 18, shadow, shadow);
}

static void drawTimeline(void) {
    const Colour grey = {0.42f, 0.48f, 0.49f, 1}, red = {1, 0.51f, 0.43f, 1};
    float now = TIMELINE_LEFT + (TIMELINE_RIGHT - TIMELINE_LEFT) * clipTime / duration;
    drawBar(TIMELINE_LEFT, TIMELINE_RIGHT, TIMELINE_Y, grey);
    drawBar(TIMELINE_LEFT, now, TIMELINE_Y, red);
    drawEllipse(now, TIMELINE_Y, 10, 10, red, red);
}

static void drawSprites(void) {
    // The library supplies the arrays and texture, but leaves these to us.
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    if (!isExploding()) WithBones_Sprite_renderAtPoint(dinoAt(clipTime), dinoLowerLeft());
    WithBones_ParticleBlaster_render(sceneDebris(), dot);
    WithBones_ParticleBlaster_render(sceneRain(), dot);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisable(GL_TEXTURE_2D);
}

static void drawFrame(int width, int height) {
    glViewport(0, 0, width, height);
    glClearColor(0.067f, 0.082f, 0.086f, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    Viewport view = fitScene(width, height);
    glViewport(view.x, view.y, view.width, view.height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, WIDTH, 0, HEIGHT, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // Textures load with their colours already multiplied by alpha.
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    drawBackground();
    drawSprites();
    drawTimeline();
}

// ---- Setup ----

static char* readFile(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) return NULL;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    char* text = size >= 0 ? calloc(1, (size_t)size + 1) : NULL;
    if (text && fread(text, 1, (size_t)size, file) != (size_t)size) {
        free(text);
        text = NULL;
    }
    fclose(file);
    return text;
}

// Needs a current OpenGL context for the textures.
static bool loadAssets(const char* assets) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/dino.json", assets);
    char* json = readFile(path);
    snprintf(path, sizeof(path), "%s/dino_red.png", assets);
    bool loaded = json && loadScene(json) && WithBones_Sprite_loadTexture(dinoAt(0), path);
    free(json);
    if (!loaded) return false;
    setSkin(WithBones_Texture_getImage(WithBones_Sprite_getTexture(dinoAt(0))));

    snprintf(path, sizeof(path), "%s/particle.png", assets);
    dot = WithBones_Texture_alloc();
    WithBones_Texture_load(dot, path);
    return WithBones_Texture_getID(dot) != 0;
}

static void showStatus(GLFWwindow* window) {
    char title[128];
    snprintf(title, sizeof(title), "WithBones: %s %.2f / %.2f s%s",
             clipName(), clipTime, duration, playing ? "" : " (paused)");
    glfwSetWindowTitle(window, title);
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <folder with dino.json, dino_red.png and particle.png>\n", argv[0]);
        return 1;
    }
    if (!glfwInit()) {
        fprintf(stderr, "Cannot start GLFW\n");
        return 1;
    }
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* window = glfwCreateWindow(WIDTH, HEIGHT, "WithBones", NULL, NULL);
    if (!window) {
        fprintf(stderr, "Cannot open an OpenGL window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    bool loaded = loadAssets(argv[1]);
    if (loaded) {
        glfwSetKeyCallback(window, onKey);
        glfwSetMouseButtonCallback(window, onMouseButton);
        printf("1 walk, 2 jump, 3 run, Space play or pause, Left and Right step, Esc quit.\n"
               "X explode, R start or stop the rain.\n"
               "Drag the timeline to scrub.\n");
        startClip(0);
    } else {
        fprintf(stderr, "Cannot load the dinosaur from %s\n", argv[1]);
    }

    double last = glfwGetTime();
    while (loaded && !glfwWindowShouldClose(window)) {
        glfwPollEvents();
        double now = glfwGetTime();
        if (dragging) dragTimeline(window);
        // Skip ahead no further than this if the window was dragged or hidden.
        float delta = fminf((float)(now - last), 0.1f);
        last = now;
        if (playing) clipTime = fmodf(clipTime + delta, duration);
        advanceEffects(clipTime, delta);

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        drawFrame(width, height);
        showStatus(window);
        glfwSwapBuffers(window);
    }

    if (dot) WithBones_Texture_free(dot);
    freeScene();
    glfwTerminate();
    return loaded ? 0 : 1;
}
