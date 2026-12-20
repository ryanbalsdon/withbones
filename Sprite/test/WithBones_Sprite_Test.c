#include "WithBones_Sprite.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Keep the fixture load and all checks active in optimized builds too.
#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test); exit(1); \
} } while (0)

static void quad(WithBones_Sprite_Layer* layer) {
    for (int i = 0; i < 4; i++)
        WithBones_Sprite_Layer_setVertex(layer, i, i % 2, i / 2, WithBones_Sprite_Layer_FollowMode_Independent);
}

static void test_sprite_lifecycle(void) {
    WithBones_Sprite* sprite = WithBones_Sprite_alloc();
    WithBones_Sprite_Layer* root = WithBones_Sprite_addLayer(sprite, "body", NULL);
    CHECK(root);
    quad(root);
    float pixels[4 * 4 * 4];
    WithBones_Sprite_renderToData(sprite, pixels, WithBones_Size_Make(4, 4));
    CHECK(pixels[3] == 1);

    CHECK(!WithBones_Sprite_addLayer(sprite, "head", "missing"));
    WithBones_Sprite_Layer* child = WithBones_Sprite_addLayer(sprite, "head", "body");
    CHECK(child && child == WithBones_Sprite_getLayer(sprite, "head"));
    quad(child);
    CHECK(!WithBones_Sprite_addLayer(sprite, "head", NULL));
    CHECK(!WithBones_Sprite_addAnimation(sprite, "move", "missing"));
    WithBones_Sprite_Animation* move = WithBones_Sprite_addAnimation(sprite, "move", "body");
    CHECK(move && !WithBones_Sprite_addAnimation(sprite, "move", "body"));
    WithBones_Sprite_Animation_newKeyframe(move, WithBones_Animation_Keyframe_Type_Translation, 0)->x = 0;
    WithBones_Sprite_Animation_newKeyframe(move, WithBones_Animation_Keyframe_Type_Translation, 2)->x = 1;
    WithBones_Sprite_Animation* track = WithBones_Sprite_addAnimation(sprite, "move", "head");
    CHECK(track);
    WithBones_Sprite_Animation_setLength(track, 4);
    CHECK(WithBones_Sprite_getAnimationLength(sprite, "move") == 4);
    WithBones_Sprite_setAnimationLength(sprite, "move", 3);
    CHECK(WithBones_Sprite_Animation_getLength(track) == 3);
    CHECK(WithBones_Sprite_Animation_getLength(move) == 3);
    WithBones_Sprite_setScale(sprite, 2);
    WithBones_Sprite_addAnimationSelection(sprite, "move", 0.5f);
    WithBones_Sprite_advanceTime(sprite, 0.5f);
    WithBones_Sprite_Mesh* mesh = WithBones_Sprite_renderToMesh(sprite);
    CHECK(WithBones_Sprite_Mesh_vertexCount(mesh) == 12);
    const float* vertices = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
    CHECK(vertices[0] == 1 && vertices[18] == 1 && vertices[21] == 3);
    WithBones_Sprite_removeAnimationSelection(sprite, "move");
    mesh = WithBones_Sprite_renderToMesh(sprite);
    CHECK(WithBones_Sprite_Mesh_getVertexBuffer(mesh)[0] == 0);

    // Draw order must span every root, even when a child comes first.
    quad(WithBones_Sprite_addLayer(sprite, "other", NULL));
    R_Dictionary* data = R_Dictionary_alloc();
    CHECK(WithBones_Sprite_toWhit(sprite, data));
    R_Dictionary* body = R_Dictionary_getArrayIndex(data, "layers", 0);
    R_Dictionary_setInt(body, "render_order", 12);
    R_Dictionary_setInt(R_Dictionary_getArrayIndex(body, "children", 0), "render_order", -2);
    CHECK(WithBones_Sprite_fromWhit(sprite, data));
    R_Dictionary_free(data);
    CHECK(WithBones_Sprite_getAnimation(sprite, "move", "head"));
    WithBones_Sprite_resetAnimationSelection(sprite, "move");
    WithBones_Sprite_setTime(sprite, 1);
    mesh = WithBones_Sprite_renderToMesh(sprite);
    vertices = WithBones_Sprite_Mesh_getVertexBuffer(mesh);
    CHECK(WithBones_Sprite_Mesh_vertexCount(mesh) == 18);
    CHECK(vertices[0] == 1 && vertices[18] == 0 && vertices[36] == 1);
    CHECK(!WithBones_Sprite_load(sprite, "{layers=[{name='broken';};];};"));
    CHECK(WithBones_Sprite_getLayer(sprite, "head"));
    WithBones_Sprite_reset(sprite);
    CHECK(!WithBones_Sprite_getLayer(sprite, "head"));
    CHECK(WithBones_Sprite_Mesh_vertexCount(WithBones_Sprite_renderToMesh(sprite)) == 0);
    CHECK(!WithBones_Sprite_free(sprite));
}

static void test_dino(void) {
    FILE* input = fopen("viewer/assets/dino.sand", "rb");
    CHECK(input);
    char text[65536] = {0};
    CHECK(fread(text, 1, sizeof(text) - 1, input) > 0 && feof(input));
    fclose(input);
    WithBones_Sprite* dino = WithBones_Sprite_alloc();
    CHECK(WithBones_Sprite_load(dino, text));
    CHECK(WithBones_Sprite_getAnimationLength(dino, "walk") == 2);
    CHECK(WithBones_Sprite_getAnimationLength(dino, "jump") == 1);
    WithBones_Sprite_resetAnimationSelection(dino, "Base Layout");
    WithBones_Sprite_addAnimationSelection(dino, "walk", 0);
    WithBones_Sprite_Mesh* mesh = WithBones_Sprite_renderToMesh(dino);
    CHECK(WithBones_Sprite_Mesh_vertexCount(mesh) == 210);
    float pose[210 * 3], uv[210 * 2];
    memcpy(pose, WithBones_Sprite_Mesh_getVertexBuffer(mesh), sizeof(pose));
    memcpy(uv, WithBones_Sprite_Mesh_getTexCoordBuffer(mesh), sizeof(uv));
    WithBones_Sprite_advanceTime(dino, 0.5f);
    mesh = WithBones_Sprite_renderToMesh(dino);
    CHECK(memcmp(pose, WithBones_Sprite_Mesh_getVertexBuffer(mesh), sizeof(pose)) != 0);
    CHECK(memcmp(uv, WithBones_Sprite_Mesh_getTexCoordBuffer(mesh), sizeof(uv)) == 0);
    WithBones_Sprite_free(dino);
}

int main(void) {
    test_sprite_lifecycle();
    test_dino();
    puts("Pass");
}
