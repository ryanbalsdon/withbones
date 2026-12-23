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

#include "stdlib.h"
#include "stdio.h"
#include "string.h"
#include <withbones/types.h>
#include <withbones/texture.h>
#include "file_tools.h"
#include "opengl.h"
#include "SOIL.h"
#include "storage.h"

struct wb_texture{
    float image_scalar_x;
    float image_scalar_y;
    int image_width;
    int image_height;
    unsigned int texture_id;    //openGL texture ID of this texture
    wb_size_t size;             //size (in pixels) of the texture

    char* filename;

    void* data;                 //image data. By default, this is erased but it's used by other systems like the particle stamps.

};

void wb_texture_load_image_data(wb_texture_t* self);
void wb_texture_load_gl_texture_data(wb_texture_t* self, const char* texture_file_name, int keep_data);
void wb_texture_load_img_file(wb_texture_t* self, const char* img_file_name);

wb_texture_t* wb_texture_alloc(void) {
    return calloc(1, sizeof(wb_texture_t));
}
wb_texture_t* wb_texture_reset(wb_texture_t* self) {
    if (self->texture_id != 0)
        glDeleteTextures(1, &self->texture_id);
    if (self->data != NULL)
        free (self->data);

    self->image_scalar_x = 0.0f;
    self->image_scalar_y = 0.0f;
    self->texture_id = 0;
    self->image_width = 0;
    self->image_height = 0;
    self->size = wb_size(0.0f, 0.0f);
    self->data = NULL;
    free(self->filename);
    self->filename = NULL;

    return self;
}
wb_texture_t* wb_texture_free(wb_texture_t* self) {
    wb_texture_reset(self);
    free(self);
    return NULL;
}

unsigned int wb_texture_get_id(const wb_texture_t* self) {
    return self ? self->texture_id : 0;
}

wb_size_t wb_texture_size(wb_texture_t* self) {
    if (self == NULL)
        return wb_size(0.0f, 0.0f);
    return wb_size(self->image_width,self->image_height);
}
wb_size_t wb_texture_scale(wb_texture_t* self) {
    if (self == NULL)
        return wb_size(0.0f, 0.0f);
    return wb_size(self->image_scalar_x,self->image_scalar_y);
}

void* wb_texture_get_data(wb_texture_t* self) {
	//NSLog(@"Requesting data from %@", fileName);
	if (self->data == NULL && self->filename && *self->filename) {
		//NSLog(@"Reallocating data for %@", fileName);
        wb_texture_load_image_data(self);
	}
	return self->data;
}

wb_image_t wb_texture_get_image(wb_texture_t* self) {
    if (self == NULL) return (wb_image_t){0};
    const unsigned char* pixels = wb_texture_get_data(self);
    return (wb_image_t){pixels, self->image_width, self->image_height};
}

void wb_texture_load_data(wb_texture_t* self, const char* texture_file_name, int keep_data) {
    wb_texture_reset(self);

    if (wb_file_test_for_extension(texture_file_name, "png"))
        wb_texture_load_gl_texture_data(self, texture_file_name, keep_data);
    else if (wb_file_test_for_extension(texture_file_name, "jpg"))
        wb_texture_load_gl_texture_data(self, texture_file_name, keep_data);
    else if (wb_file_test_for_extension(texture_file_name, "image"))
        wb_texture_load_img_file(self, texture_file_name);
    else printf("Bad Texture Type: %s\n", texture_file_name);
}

void wb_texture_load(wb_texture_t* self, const char* texture_file_name) {
    wb_texture_load_data(self, texture_file_name, YES);
}

void wb_texture_load_img_file(wb_texture_t* self, const char* img_file_name) {
    char path[512];
    char line[256];
    wb_file_get_path(img_file_name, path);
    //if (path[0] == 0)
    //    return;
    FILE* image_file = fopen(path,"r");
    if (!image_file) {
        printf("Failed to load image file: %s", path);
        return;
    }

    if (!fgets(line, sizeof(line), image_file) || strncmp(line, "#IMG1", 5) != 0) {
        fclose(image_file);
        return;
    }

    char filename[512] = {0};
    float file_width = 0.0f;
    float file_height = 0.0f;
    int keep_data = NO;

    while (fgets(line, 256, image_file)) {
        line[strcspn(line, "\r\n")] = 0;
        char* command = line;
        char* setting = strchr(line, '=');
        if (setting) {
            setting[0] = '\0';
            setting++;
        }

        while (command[0] == ' ')  command++;
        if (strchr(command, ' '))  strchr(command, ' ')[0] = 0;
        if (setting) {
            while (setting[0] == ' ') setting++;
            if (strchr(setting, ' ')) strchr(setting, ' ')[0] = 0;
        }

        if (strcmp(command, "file") == 0) {
            if (setting) strcpy(filename, setting);
        }
        else if (strcmp(command, "width") == 0) {
            if (setting) file_width = (float)atof(setting);
        }
        else if (strcmp(command, "height") == 0) {
            if (setting) file_height = (float)atof(setting);
        }
        else if (strcmp(command, "keepdata") == 0) {
            keep_data = YES;
        }
        else printf("Image File Unknown Command: %s\n", line);
    }

    fclose(image_file);
    if (!filename[0]) return;
    wb_texture_load_gl_texture_data(self, filename, keep_data);
    if (file_width > 0.0f) {
        self->size.width = file_width;
    }
    if (file_height > 0.0f) {
        self->size.height = file_height;
    }

}

void wb_texture_load_image_data(wb_texture_t* self) {
    int channels;
    char realpath[1024];
    int height, width;
    wb_file_get_path(self->filename, realpath);
    self->data = SOIL_load_image(realpath, &width, &height, &channels, SOIL_LOAD_RGBA);
	if (self->data == nil) {
        printf("Error loading texture: %s. Reason: %s\n", self->filename, SOIL_last_result());
        return;
    }

    self->image_height = height;
    self->image_width = width;
    self->size = wb_size((float)self->image_width, (float)self->image_height);
    self->image_scalar_x = 1.0f;
	self->image_scalar_y = 1.0f;
}

void wb_texture_load_gl_texture_data(wb_texture_t* self, const char* texture_file_name, int keep_data) {
    printf("Loading texture resource from disk: %s\n", texture_file_name);
    float time1 = wb_get_absolute_time();

    if (!wb_set_string(&self->filename, texture_file_name)) return;

    wb_texture_load_image_data(self);

    if (!self->data) return;
    self->texture_id = SOIL_create_OGL_texture((unsigned char*)self->data, self->image_width, self->image_height, 4, 0, SOIL_FLAG_MULTIPLY_ALPHA);

    float time2 = wb_get_absolute_time();
	printf("Time taken to load resource: %f\n", time2-time1);
	printf("Resource Name: %d\n", self->texture_id);
}

void wb_texture_load_image(wb_texture_t* self, wb_image_t image) {
    wb_texture_reset(self);
    if (!image.pixels || image.width <= 0 || image.height <= 0) return;
    size_t bytes = (size_t)image.width * image.height * 4;
    unsigned char* pixels = malloc(bytes);
    if (!pixels) return;
    // OpenGL wants colours multiplied by alpha, but getImage returns them separate.
    for (size_t i = 0; i < bytes; ++i)
        pixels[i] = i % 4 == 3 ? image.pixels[i] : (image.pixels[i] * image.pixels[i | 3] + 127) / 255;

    int bound = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    glGenTextures(1, &self->texture_id);
    glBindTexture(GL_TEXTURE_2D, self->texture_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glBindTexture(GL_TEXTURE_2D, bound);

    memcpy(pixels, image.pixels, bytes);
    self->data = pixels;
    self->image_width = image.width;
    self->image_height = image.height;
    self->size = wb_size((float)image.width, (float)image.height);
    self->image_scalar_x = 1.0f;
    self->image_scalar_y = 1.0f;
}

void wb_texture_render(wb_texture_t* self) {
    //printf("wb_texture_render\n");
    wb_texture_render_at_point(self, wb_point(0.0f, 0.0f));
}

void wb_texture_render_with_width(wb_texture_t* self, float pixels) {
    //printf("wb_texture_render_with_width %f\n", pixels);
    wb_texture_render_at_point_with_width(self, pixels, wb_point(0.0f, 0.0f));
}

void wb_texture_render_at_point_with_width(wb_texture_t* self, float width, wb_point_t point) {
    //printf("wb_texture_render_at_point_with_width %f (%f, %f)\n", width, point.x, point.y);
    float height_over_width = ((GLfloat)self->image_height * self->image_scalar_y) / ((GLfloat)self->image_width  * self->image_scalar_x);
    float height = width*height_over_width;
    wb_rect_t texture_rect_t = wb_rect(point.x - width/2.0f,
									point.y - height/2.0f,
									width, height);
    wb_texture_render_with_rect(self, texture_rect_t);
}

void wb_texture_render_at_point(wb_texture_t* self, wb_point_t point) {
    //printf("wb_texture_render_at_point (%f, %f)\n", point.x, point.y);
	wb_rect_t texture_rect_t = wb_rect(point.x - self->size.width/2.0f,
									point.y - self->size.height/2.0f,
									self->size.width, self->size.height);
    wb_texture_render_with_rect(self, texture_rect_t);
}

void wb_texture_render_with_rect(wb_texture_t* self, wb_rect_t rect) {
    //printf("wb_texture_render_with_rect [(%f, %f), (%f, %f)]\n", rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
	wb_rect_t atlas_rect_t = wb_rect(0.0f, 0.0f, 1.0f, 1.0f);
    wb_texture_render_with_atlas_rect(self, rect, atlas_rect_t);

}

void wb_texture_render_with_atlas_rect(wb_texture_t* self, wb_rect_t vert_rect, wb_rect_t tex_rect) {
    //printf("wb_texture_render_with_atlas_rect [(%f, %f), (%f, %f)] [(%f, %f), (%f, %f)]\n", vert_rect.origin.x, vert_rect.origin.y, vert_rect.size.width, vert_rect.size.height, tex_rect.origin.x, tex_rect.origin.y, tex_rect.size.width, tex_rect.size.height);
	GLfloat coordinates[] = {
		tex_rect.origin.x*self->image_scalar_x,						(tex_rect.origin.y + tex_rect.size.height)*self->image_scalar_y,
		(tex_rect.origin.x + tex_rect.size.width)*self->image_scalar_x,	(tex_rect.origin.y + tex_rect.size.height)*self->image_scalar_y,
		tex_rect.origin.x*self->image_scalar_x,						tex_rect.origin.y*self->image_scalar_y,
		(tex_rect.origin.x + tex_rect.size.width)*self->image_scalar_x,	tex_rect.origin.y*self->image_scalar_y };

	GLfloat vertices[] = {
		vert_rect.origin.x,							vert_rect.origin.y,							0.0,
		vert_rect.origin.x + vert_rect.size.width,	vert_rect.origin.y,							0.0,
		vert_rect.origin.x,							vert_rect.origin.y + vert_rect.size.height,	0.0,
		vert_rect.origin.x + vert_rect.size.width,	vert_rect.origin.y + vert_rect.size.height,	0.0 };

	int current_texture = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &current_texture);
	if (current_texture != self->texture_id)
		glBindTexture(GL_TEXTURE_2D, self->texture_id);
	glVertexPointer(3, GL_FLOAT, 0, vertices);
	glTexCoordPointer(2, GL_FLOAT, 0, coordinates);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
