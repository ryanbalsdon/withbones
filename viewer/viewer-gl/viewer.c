// The WithBones demo in a native window, drawn with OpenGL.
//
// Everything on screen comes from viewer-shared/interface.c, which the web viewer
// uses too. This file opens the window, passes on input and draws the pictures.

#include "../viewer-shared/interface.h"
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <stdlib.h>

static WithBones_Texture* textures[IMAGE_COUNT];
static int versions[IMAGE_COUNT];
// The font reads its file for as long as it is used.
static char* ttf;

// ---- Input ----

static void onKey(GLFWwindow* window, int key, int scancode, int action, int mods) {
    bool isArrow = key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT;
    if (action == GLFW_RELEASE || (action == GLFW_REPEAT && !isArrow)) return;
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, true);
    else if (isArrow) pressKey(key == GLFW_KEY_LEFT ? '<' : '>');
    // GLFW uses the character itself for letters, digits and space.
    else if (key < 128) pressKey((char)key);
}

static void onMouseMove(GLFWwindow* window, double x, double y) {
    movePointer((float)x, (float)y);
}

static void onMouseButton(GLFWwindow* window, int button, int action, int mods) {
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    if (action == GLFW_PRESS) pressPointer((float)x, (float)y);
    else releasePointer((float)x, (float)y);
}

static void onMouseEnter(GLFWwindow* window, int entered) {
    // Keep dragging the timeline outside the window until the button is released.
    if (!entered && glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) != GLFW_PRESS) forgetPointer();
}

// ---- Drawing ----

static void updateTextImages(void) {
    for (int i = 0; i < IMAGE_COUNT; ++i) {
        if (versions[i] == imageVersion(i)) continue;
        versions[i] = imageVersion(i);
        WithBones_Texture_loadImage(textures[i], imagePixels(i));
    }
}

static void drawFrame(int width, int height) {
    glViewport(0, 0, width, height);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    WithBones_Rect view = visibleRect();
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(view.origin.x, view.origin.x + view.size.width, view.origin.y, view.origin.y + view.size.height, -1, 1);
    glMatrixMode(GL_MODELVIEW);

    // Colours are already multiplied by alpha.
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    // The library supplies the arrays and texture, but leaves these to us.
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);

    Picture pictures[MAX_PICTURES];
    int count = buildPictures(pictures);
    updateTextImages();
    for (int i = 0; i < count; ++i) {
        if (WithBones_Sprite_Mesh_vertexCount(pictures[i].mesh) == 0) continue;
        glLoadIdentity();
        glTranslatef(pictures[i].offset.x, pictures[i].offset.y, 0);
        // Drawing with a colour array leaves the current colour undefined.
        glColor4f(1, 1, 1, 1);
        WithBones_Sprite_Mesh_renderWithTexID(pictures[i].mesh, WithBones_Texture_getID(textures[pictures[i].image]));
    }
}

// ---- Setup ----

static char* readFile(const char* folder, const char* name) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", folder, name);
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

static void loadTexture(ImageName image, const char* folder, const char* name) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", folder, name);
    WithBones_Texture_load(textures[image], path);
}

// Needs a current OpenGL context for the textures.
static bool loadAssets(const char* assets) {
    char* json = readFile(assets, "dino.json");
    ttf = readFile(assets, "TitanOne-Regular.ttf");
    bool loaded = json && ttf && startInterface(json, ttf, "OpenGL");
    free(json);
    if (!loaded) return false;

    for (int i = 0; i < IMAGE_COUNT; ++i) textures[i] = WithBones_Texture_alloc();
    WithBones_Texture_loadImage(textures[IMAGE_NONE], (WithBones_Image){(const unsigned char[]){255, 255, 255, 255}, 1, 1});
    loadTexture(IMAGE_SKIN, assets, "dino_red.png");
    loadTexture(IMAGE_DOT, assets, "particle.png");
    updateTextImages();
    setSkin(WithBones_Texture_getImage(textures[IMAGE_SKIN]));
    for (int i = 0; i < IMAGE_COUNT; ++i)
        if (!WithBones_Texture_getID(textures[i])) return false;
    return true;
}

static void freeAssets(void) {
    for (int i = 0; i < IMAGE_COUNT; ++i)
        if (textures[i]) WithBones_Texture_free(textures[i]);
    stopInterface();
    free(ttf);
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <viewer-shared/assets folder>\n", argv[0]);
        return 1;
    }
    if (!glfwInit()) {
        fprintf(stderr, "Cannot start GLFW\n");
        return 1;
    }
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* window = glfwCreateWindow(1000, 860, "WithBones", NULL, NULL);
    if (!window) {
        fprintf(stderr, "Cannot open an OpenGL window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    GLFWcursor* hand = glfwCreateStandardCursor(GLFW_HAND_CURSOR);

    bool loaded = loadAssets(argv[1]);
    if (loaded) {
        glfwSetKeyCallback(window, onKey);
        glfwSetCursorPosCallback(window, onMouseMove);
        glfwSetMouseButtonCallback(window, onMouseButton);
        glfwSetCursorEnterCallback(window, onMouseEnter);
        printf("Keys: 1 walk, 2 jump, 3 run, 4 clock, X explode, R rain,\n"
               "Space play or pause, Left and Right step, Esc quit.\n");
    } else {
        fprintf(stderr, "Cannot load the demo from %s\n", argv[1]);
    }

    double last = glfwGetTime();
    while (loaded && !glfwWindowShouldClose(window)) {
        // The window is measured in points and the framebuffer in pixels.
        int width, height, pixelWidth, pixelHeight;
        glfwGetWindowSize(window, &width, &height);
        glfwGetFramebufferSize(window, &pixelWidth, &pixelHeight);
        if (width > 0) resizeInterface(width, height, (float)pixelWidth / width);

        glfwPollEvents();
        glfwSetCursor(window, isPointerOnControl() ? hand : NULL);
        double now = glfwGetTime();
        advanceInterface((float)(now - last));
        last = now;
        drawFrame(pixelWidth, pixelHeight);
        glfwSwapBuffers(window);
    }

    freeAssets();
    glfwTerminate();
    return loaded ? 0 : 1;
}
