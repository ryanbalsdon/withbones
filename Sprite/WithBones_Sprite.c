/*
 *    Copyright 2012 Ryan Balsdon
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

#include "WithBones_Sprite.h"
#include "WithBones_Sprite_Layer_internal.h"
#ifndef WITHBONES_MESH_ONLY
#include "OpenGLHelperFunctions.h"
#endif
#include "../internal/WithBones_JSON.h"
#include "../internal/WithBones_Storage.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>

WB_DEFINE_ARRAY(RootLayers, WithBones_Sprite_Layer*)

struct WithBones_Sprite {
    RootLayers layers;
    WithBones_Sprite_Mesh* mesh;
#ifndef WITHBONES_MESH_ONLY
    WithBones_Texture* texture;
#endif
    float scale;
    float time;
};

static WithBones_Sprite_Layer* appendRoot(RootLayers* layers) {
    if (!RootLayers_reserveOne(layers)) return NULL;
    WithBones_Sprite_Layer* layer = WithBones_Sprite_Layer_alloc();
    if (layer) layers->items[layers->count++] = layer;
    return layer;
}

static void freeRoots(RootLayers* layers) {
    for (int i = 0; i < layers->count; ++i)
        WithBones_Sprite_Layer_free(layers->items[i]);
    free(layers->items);
    *layers = (RootLayers){0};
}

WithBones_Sprite* WithBones_Sprite_alloc(void) {
    WithBones_Sprite* self = calloc(1, sizeof(*self));
    if (!self) return NULL;
    self->mesh = WithBones_Sprite_Mesh_alloc();
    self->scale = 1.0f;
    return self;
}

WithBones_Sprite* WithBones_Sprite_reset(WithBones_Sprite* self) {
    freeRoots(&self->layers);
    WithBones_Sprite_Mesh_reset(self->mesh);
#ifndef WITHBONES_MESH_ONLY
    if (self->texture) self->texture = WithBones_Texture_free(self->texture);
#endif
    self->scale = 1.0f;
    self->time = 0;
    return self;
}

WithBones_Sprite* WithBones_Sprite_free(WithBones_Sprite* self) {
    if (!self) return NULL;
    WithBones_Sprite_reset(self);
    WithBones_Sprite_Mesh_free(self->mesh);
    free(self);
    return NULL;
}

static WithBones_Sprite* readSprite(WithBones_Sprite* self, yyjson_val* object) {
    yyjson_val* scale = yyjson_obj_get(object, "scale");
    yyjson_val* list = yyjson_obj_get(object, "layers");
    bool single = yyjson_obj_get(object, "animation_controller") != NULL;
    if (!single && !scale && !yyjson_arr_size(list)) return NULL;

    // Parse into temporary roots so a failed reload preserves the current sprite.
    RootLayers layers = {0};
    bool valid = true;
    if (single) {
        WithBones_Sprite_Layer* layer = appendRoot(&layers);
        valid = layer && WithBones_Sprite_Layer_fromJSON(layer, object);
    } else {
        size_t i, count;
        yyjson_val* data;
        yyjson_arr_foreach(list, i, count, data) {
            WithBones_Sprite_Layer* layer = appendRoot(&layers);
            valid = layer && WithBones_Sprite_Layer_fromJSON(layer, data);
            if (!valid) break;
        }
    }
    if (!valid) {
        freeRoots(&layers);
        return NULL;
    }
    WithBones_Sprite_reset(self);
    self->layers = layers;
    if (scale) self->scale = wb_getFloat(object, "scale");
    return self;
}

// The parsed document lives in one block sized for the worst case.
WithBones_Sprite* WithBones_Sprite_load(WithBones_Sprite* self, const char* text) {
    if (!self || !text) return NULL;
    size_t length = strlen(text);
    size_t size = yyjson_read_max_memory_usage(length, 0);
    void* memory = size ? malloc(size) : NULL;
    if (!memory) return NULL;
    yyjson_alc pool;
    yyjson_alc_pool_init(&pool, memory, size);
    // yyjson leaves the text alone unless asked to parse in place.
    yyjson_doc* doc = yyjson_read_opts((char*)text, length, 0, &pool, NULL);
    WithBones_Sprite* result = readSprite(self, yyjson_doc_get_root(doc));
    free(memory);
    return result;
}

static bool writeSprite(WithBones_Sprite* self, yyjson_mut_doc* doc) {
    yyjson_mut_val* object = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, object);
    if (!yyjson_mut_obj_add_float(doc, object, "scale", self->scale)) return false;
    yyjson_mut_val* list = yyjson_mut_obj_add_arr(doc, object, "layers");
    for (int i = 0; i < self->layers.count; ++i) {
        yyjson_mut_val* layer = yyjson_mut_arr_add_obj(doc, list);
        if (!layer || !WithBones_Sprite_Layer_toJSON(self->layers.items[i], doc, layer)) return false;
    }
    return list != NULL;
}

size_t WithBones_Sprite_save(WithBones_Sprite* self, char* buffer, size_t size) {
    if (!self || !buffer || !size) return 0;
    buffer[0] = 0;
    // Every key and value takes over four bytes of output on average, so a
    // document that outgrows this block would not fit the buffer either.
    size_t values = size / 4 + 1;
    const size_t overhead = 1024;
    if (values > (SIZE_MAX - overhead) / sizeof(yyjson_mut_val)) return 0;
    size_t bytes = values * sizeof(yyjson_mut_val) + overhead;
    void* memory = malloc(bytes);
    if (!memory) return 0;
    yyjson_alc pool;
    yyjson_alc_pool_init(&pool, memory, bytes);
    yyjson_mut_doc* doc = yyjson_mut_doc_new(&pool);
    yyjson_mut_doc_set_val_pool_size(doc, values);
    size_t length = writeSprite(self, doc) ? yyjson_mut_write_buf(buffer, size, doc, 0, NULL) : 0;
    if (!length) buffer[0] = 0;
    free(memory);
    return length;
}

WithBones_Sprite_Layer* WithBones_Sprite_getLayer(WithBones_Sprite* self, const char* name) {
    for (int i = 0; i < self->layers.count; ++i) {
        WithBones_Sprite_Layer* layer = self->layers.items[i];
        WithBones_Sprite_Layer* found = WithBones_Sprite_Layer_findLayerWithName(layer, name);
        if (found) return found;
    }
    return NULL;
}

WithBones_Sprite_Layer* WithBones_Sprite_addLayer(WithBones_Sprite* self, const char* name, const char* parentLayerName) {
    if (!name || !*name || WithBones_Sprite_getLayer(self, name)) return NULL;
    WithBones_Sprite_Layer* layer;
    if (parentLayerName) {
        WithBones_Sprite_Layer* parent = WithBones_Sprite_getLayer(self, parentLayerName);
        if (!parent) return NULL;
        layer = WithBones_Sprite_Layer_newChild(parent);
    } else {
        layer = appendRoot(&self->layers);
    }
    if (!layer) return NULL;
    WithBones_Sprite_Layer_setName(layer, name);
    return layer;
}

WithBones_Sprite_Animation* WithBones_Sprite_getAnimation(WithBones_Sprite* self, const char* name, const char* layerName) {
    WithBones_Sprite_Layer* layer = WithBones_Sprite_getLayer(self, layerName);
    return layer && name ? WithBones_Sprite_Layer_getAnimation(layer, name) : NULL;
}

WithBones_Sprite_Animation* WithBones_Sprite_addAnimation(WithBones_Sprite* self, const char* name, const char* layerName) {
    WithBones_Sprite_Layer* layer = WithBones_Sprite_getLayer(self, layerName);
    if (!layer || !name || !*name || WithBones_Sprite_Layer_getAnimation(layer, name)) return NULL;
    return WithBones_Sprite_Layer_newAnimation(layer, name);
}

static float trackLength(WithBones_Sprite_Layer* layer, const char* name, const float* newLength) {
    WithBones_Sprite_Animation* animation = WithBones_Sprite_Layer_getAnimation(layer, name);
    if (animation && newLength) WithBones_Sprite_Animation_setLength(animation, *newLength);
    float length = animation ? WithBones_Sprite_Animation_getLength(animation) : 0;
    WithBones_Sprite_Layer* child;
    for (int i = 0; (child = WithBones_Sprite_Layer_childAt(layer, i)); ++i)
        length = fmaxf(length, trackLength(child, name, newLength));
    return length;
}

float WithBones_Sprite_getAnimationLength(WithBones_Sprite* self, const char* name) {
    float length = 0;
    for (int i = 0; i < self->layers.count; ++i)
        length = fmaxf(length, trackLength(self->layers.items[i], name, NULL));
    return length;
}

void WithBones_Sprite_setAnimationLength(WithBones_Sprite* self, const char* name, float length) {
    if (!isfinite(length) || length <= 0) return;
    for (int i = 0; i < self->layers.count; ++i)
        trackLength(self->layers.items[i], name, &length);
}

void WithBones_Sprite_addAnimationSelection(WithBones_Sprite* self, const char* name, float startOffset) {
    for (int i = 0; i < self->layers.count; ++i)
        WithBones_Sprite_Layer_addAnimationSelection(self->layers.items[i], name, startOffset);
}

void WithBones_Sprite_removeAnimationSelection(WithBones_Sprite* self, const char* name) {
    for (int i = 0; i < self->layers.count; ++i)
        WithBones_Sprite_Layer_removeAnimationSelection(self->layers.items[i], name);
}

void WithBones_Sprite_resetAnimationSelection(WithBones_Sprite* self, const char* name) {
    for (int i = 0; i < self->layers.count; ++i)
        WithBones_Sprite_Layer_resetAnimationSelection(self->layers.items[i], name);
}

void WithBones_Sprite_setTime(WithBones_Sprite* self, float time) {
    self->time = time;
}

void WithBones_Sprite_advanceTime(WithBones_Sprite* self, float delta) {
    self->time += delta;
}

void WithBones_Sprite_setScale(WithBones_Sprite* self, float scale) {
    self->scale = scale;
}

WithBones_Sprite_Mesh* WithBones_Sprite_renderToMesh(WithBones_Sprite* self) {
    WithBones_2DGL_Matrix transform = WithBones_2DGL_Matrix_Identity();
    transform.m11 = transform.m22 = self->scale;
    for (int i = 0; i < self->layers.count; ++i)
        WithBones_Sprite_Layer_internalSetTime(self->layers.items[i], self->time, transform);

    WithBones_Sprite_Mesh_beginCompiling(self->mesh);
    int order = INT_MIN;
    for (;;) {
        int next = order;
        for (int i = 0; i < self->layers.count; ++i)
            WithBones_Sprite_Layer_renderPass(self->layers.items[i], self->mesh, transform, order, &next);
        if (next == order) break;
        order = next;
    }
    WithBones_Sprite_Mesh_endCompiling(self->mesh);
    return self->mesh;
}

#ifndef WITHBONES_MESH_ONLY
bool WithBones_Sprite_loadTexture(WithBones_Sprite* self, const char* textureName) {
    if (!textureName || !*textureName) return false;
    WithBones_Texture* texture = WithBones_Texture_alloc();
    WithBones_Texture_load(texture, textureName);
    if (!WithBones_Texture_getID(texture)) {
        WithBones_Texture_free(texture);
        return false;
    }
    if (self->texture) WithBones_Texture_free(self->texture);
    self->texture = texture;
    return true;
}

WithBones_Texture* WithBones_Sprite_getTexture(WithBones_Sprite* self) {
    return self->texture;
}

void WithBones_Sprite_renderToData(WithBones_Sprite* self, float* data, WithBones_Size size) {
    WithBones_Rect visible = WithBones_Rect_Make(0, 0, self->scale * size.width / size.height, self->scale);
    WithBones_Sprite_Mesh_renderRectToData(WithBones_Sprite_renderToMesh(self), visible, data, size, WithBones_Texture_getImage(self->texture));
}

void WithBones_Sprite_renderAtPoint(WithBones_Sprite* self, WithBones_Point lowerLeft) {
    WithBones_Sprite_Mesh* mesh = WithBones_Sprite_renderToMesh(self);
    glPushMatrix();
    glTranslatef(lowerLeft.x, lowerLeft.y, 0);
    WithBones_Sprite_Mesh_renderWithTexID(mesh, WithBones_Texture_getID(self->texture));
    glPopMatrix();
}

void WithBones_Sprite_render(WithBones_Sprite* self) {
    WithBones_Sprite_renderAtPoint(self, WithBones_Point_Make(0, 0));
}

void WithBones_Sprite_renderWithCenter(WithBones_Sprite* self, WithBones_Point center) {
    center.x -= self->scale / 2;
    center.y -= self->scale / 2;
    WithBones_Sprite_renderAtPoint(self, center);
}
#endif
