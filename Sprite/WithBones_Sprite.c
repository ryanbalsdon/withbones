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
#include "R_ObjectArray.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>

struct WithBones_Sprite {
    R_ObjectArray* layers;
    WithBones_Sprite_Mesh* mesh;
#ifndef WITHBONES_MESH_ONLY
    WithBones_Texture* texture;
#endif
    float scale;
    float time;
};

static void* allocLayer(void) {
    return WithBones_Sprite_Layer_alloc();
}

static void* freeLayer(void* layer) {
    return WithBones_Sprite_Layer_free(layer);
}

WithBones_Sprite* WithBones_Sprite_alloc(void) {
    WithBones_Sprite* self = calloc(1, sizeof(*self));
    if (!self) return NULL;
    self->layers = R_ObjectArray_alloc();
    self->mesh = WithBones_Sprite_Mesh_alloc();
    self->scale = 1.0f;
    return self;
}

WithBones_Sprite* WithBones_Sprite_reset(WithBones_Sprite* self) {
    R_ObjectArray_removeManagedAll(self->layers, freeLayer);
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
    R_ObjectArray_free(self->layers);
    WithBones_Sprite_Mesh_free(self->mesh);
    free(self);
    return NULL;
}

R_Dictionary* WithBones_Sprite_toWhit(WithBones_Sprite* self, R_Dictionary* whit) {
    R_Dictionary_reset(whit);
    R_Dictionary_setFloat(whit, "scale", self->scale);
    for (int i = 0; i < R_ObjectArray_length(self->layers); ++i) {
        R_Dictionary* data = R_Dictionary_addToArray(whit, "layers");
        if (!WithBones_Sprite_Layer_toWhit(R_ObjectArray_pointerAtIndex(self->layers, i), data))
            return NULL;
    }
    return whit;
}

WithBones_Sprite* WithBones_Sprite_fromWhit(WithBones_Sprite* self, R_Dictionary* whit) {
    if (!self || !whit) return NULL;
    bool single = R_Dictionary_doesKeyExist(whit, "animation_controller");
    int count = single ? 1 : R_Dictionary_getArraySize(whit, "layers");
    if (!count && !R_Dictionary_doesKeyExist(whit, "scale")) return NULL;

    // Parse into temporary roots so a failed reload preserves the current sprite.
    R_ObjectArray* layers = R_ObjectArray_alloc();
    for (int i = 0; i < count; ++i) {
        R_Dictionary* data = single ? whit : R_Dictionary_getArrayIndex(whit, "layers", i);
        WithBones_Sprite_Layer* layer = R_ObjectArray_addManagedPointer(layers, allocLayer);
        if (!WithBones_Sprite_Layer_fromWhit(layer, data)) {
            R_ObjectArray_removeManagedAll(layers, freeLayer);
            R_ObjectArray_free(layers);
            return NULL;
        }
    }
    WithBones_Sprite_reset(self);
    R_ObjectArray_free(self->layers);
    self->layers = layers;
    if (R_Dictionary_doesKeyExist(whit, "scale"))
        self->scale = R_Dictionary_getFloat(whit, "scale");
    return self;
}

WithBones_Sprite* WithBones_Sprite_load(WithBones_Sprite* self, const char* text) {
    if (!text) return NULL;
    R_String* source = R_String_alloc();
    R_Dictionary* data = R_Dictionary_alloc();
    R_String_setString(source, text);
    WithBones_Sprite* result = WithBones_Sprite_fromWhit(self, R_String_objectize(data, source));
    R_Dictionary_free(data);
    R_String_free(source);
    return result;
}

WithBones_Sprite_Layer* WithBones_Sprite_getLayer(WithBones_Sprite* self, const char* name) {
    for (int i = 0; i < R_ObjectArray_length(self->layers); ++i) {
        WithBones_Sprite_Layer* layer = R_ObjectArray_pointerAtIndex(self->layers, i);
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
        layer = R_ObjectArray_addManagedPointer(self->layers, allocLayer);
    }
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
    for (int i = 0; i < R_ObjectArray_length(self->layers); ++i)
        length = fmaxf(length, trackLength(R_ObjectArray_pointerAtIndex(self->layers, i), name, NULL));
    return length;
}

void WithBones_Sprite_setAnimationLength(WithBones_Sprite* self, const char* name, float length) {
    if (!isfinite(length) || length <= 0) return;
    for (int i = 0; i < R_ObjectArray_length(self->layers); ++i)
        trackLength(R_ObjectArray_pointerAtIndex(self->layers, i), name, &length);
}

void WithBones_Sprite_addAnimationSelection(WithBones_Sprite* self, const char* name, float startOffset) {
    for (int i = 0; i < R_ObjectArray_length(self->layers); ++i)
        WithBones_Sprite_Layer_addAnimationSelection(R_ObjectArray_pointerAtIndex(self->layers, i), name, startOffset);
}

void WithBones_Sprite_removeAnimationSelection(WithBones_Sprite* self, const char* name) {
    for (int i = 0; i < R_ObjectArray_length(self->layers); ++i)
        WithBones_Sprite_Layer_removeAnimationSelection(R_ObjectArray_pointerAtIndex(self->layers, i), name);
}

void WithBones_Sprite_resetAnimationSelection(WithBones_Sprite* self, const char* name) {
    for (int i = 0; i < R_ObjectArray_length(self->layers); ++i)
        WithBones_Sprite_Layer_resetAnimationSelection(R_ObjectArray_pointerAtIndex(self->layers, i), name);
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
    for (int i = 0; i < R_ObjectArray_length(self->layers); ++i)
        WithBones_Sprite_Layer_internalSetTime(R_ObjectArray_pointerAtIndex(self->layers, i), self->time, transform);

    WithBones_Sprite_Mesh_beginCompiling(self->mesh);
    int order = INT_MIN;
    for (;;) {
        int next = order;
        for (int i = 0; i < R_ObjectArray_length(self->layers); ++i)
            WithBones_Sprite_Layer_renderPass(R_ObjectArray_pointerAtIndex(self->layers, i), self->mesh, transform, order, &next);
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

void WithBones_Sprite_renderToData(WithBones_Sprite* self, float* data, WithBones_Size size) {
    WithBones_Sprite_Mesh_renderToData(WithBones_Sprite_renderToMesh(self), data, size, self->texture);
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
