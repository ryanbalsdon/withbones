// The WithBones demo in a native window, drawn with OpenGL.
//
// Everything on screen comes from shared/interface.c, which the web viewer
// uses too. This file opens the window, passes on input and draws the pictures.

#include "../shared/interface.h"
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <stdlib.h>

static wb_texture_t* textures[IMAGE_COUNT];
static int versions[IMAGE_COUNT];
// The font reads its file for as long as it is used.
static char* ttf;

// ---- Input ----

static void on_key(GLFWwindow* window, int key, int scancode, int action, int mods) {
    bool is_arrow = key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT;
    if (action == GLFW_RELEASE || (action == GLFW_REPEAT && !is_arrow)) return;
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, true);
    else if (is_arrow) press_key(key == GLFW_KEY_LEFT ? '<' : '>');
    // GLFW uses the character itself for letters, digits and space.
    else if (key < 128) press_key((char)key);
}

static void on_mouse_move(GLFWwindow* window, double x, double y) {
    move_pointer((float)x, (float)y);
}

static void on_mouse_button(GLFWwindow* window, int button, int action, int mods) {
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    if (action == GLFW_PRESS) press_pointer((float)x, (float)y);
    else release_pointer((float)x, (float)y);
}

static void on_mouse_enter(GLFWwindow* window, int entered) {
    // Keep dragging the timeline outside the window until the button is released.
    if (!entered && glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) != GLFW_PRESS) forget_pointer();
}

// ---- Drawing ----

static void update_text_images(void) {
    for (int i = 0; i < IMAGE_COUNT; ++i) {
        if (versions[i] == image_version(i)) continue;
        versions[i] = image_version(i);
        wb_texture_load_image(textures[i], image_pixels(i));
    }
}

static void draw_frame(int width, int height) {
    glViewport(0, 0, width, height);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    wb_rect_t view = visible_rect();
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

    picture_t pictures[MAX_PICTURES];
    int count = build_pictures(pictures);
    update_text_images();
    for (int i = 0; i < count; ++i) {
        if (wb_mesh_vertex_count(pictures[i].mesh) == 0) continue;
        glLoadIdentity();
        glTranslatef(pictures[i].offset.x, pictures[i].offset.y, 0);
        // Drawing with a colour array leaves the current colour undefined.
        glColor4f(1, 1, 1, 1);
        wb_mesh_render_with_tex_id(pictures[i].mesh, wb_texture_get_id(textures[pictures[i].image]));
    }
}

// ---- Setup ----

static char* read_file(const char* folder, const char* name) {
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

static void load_texture(image_name_t image, const char* folder, const char* name) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", folder, name);
    wb_texture_load(textures[image], path);
}

// Needs a current OpenGL context for the textures.
static bool load_assets(const char* assets) {
    char* json = read_file(assets, "dino.json");
    ttf = read_file(assets, "TitanOne-Regular.ttf");
    bool loaded = json && ttf && start_interface(json, ttf, "OpenGL");
    free(json);
    if (!loaded) return false;

    for (int i = 0; i < IMAGE_COUNT; ++i) textures[i] = wb_texture_alloc();
    wb_texture_load_image(textures[IMAGE_NONE], (wb_image_t){(const unsigned char[]){255, 255, 255, 255}, 1, 1});
    load_texture(IMAGE_SKIN, assets, "dino_red.png");
    load_texture(IMAGE_DOT, assets, "particle.png");
    update_text_images();
    set_skin(wb_texture_get_image(textures[IMAGE_SKIN]));
    for (int i = 0; i < IMAGE_COUNT; ++i)
        if (!wb_texture_get_id(textures[i])) return false;
    return true;
}

static void free_assets(void) {
    for (int i = 0; i < IMAGE_COUNT; ++i)
        if (textures[i]) wb_texture_free(textures[i]);
    stop_interface();
    free(ttf);
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <shared/assets folder>\n", argv[0]);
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

    bool loaded = load_assets(argv[1]);
    if (loaded) {
        glfwSetKeyCallback(window, on_key);
        glfwSetCursorPosCallback(window, on_mouse_move);
        glfwSetMouseButtonCallback(window, on_mouse_button);
        glfwSetCursorEnterCallback(window, on_mouse_enter);
        printf("Keys: 1 walk, 2 jump, 3 run, 4 clock, X explode, R rain,\n"
               "Space play or pause, Left and Right step, Esc quit.\n");
    } else {
        fprintf(stderr, "Cannot load the demo from %s\n", argv[1]);
    }

    double last = glfwGetTime();
    while (loaded && !glfwWindowShouldClose(window)) {
        // The window is measured in points and the framebuffer in pixels.
        int width, height, pixel_width, pixel_height;
        glfwGetWindowSize(window, &width, &height);
        glfwGetFramebufferSize(window, &pixel_width, &pixel_height);
        if (width > 0) resize_interface(width, height, (float)pixel_width / width);

        glfwPollEvents();
        glfwSetCursor(window, is_pointer_on_control() ? hand : NULL);
        double now = glfwGetTime();
        advance_interface((float)(now - last));
        last = now;
        draw_frame(pixel_width, pixel_height);
        glfwSwapBuffers(window);
    }

    free_assets();
    glfwTerminate();
    return loaded ? 0 : 1;
}
