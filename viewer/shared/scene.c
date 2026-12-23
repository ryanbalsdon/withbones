#include "scene.h"
#include "text.h"
#include <withbones/collision.h>
#include <stdio.h>

static const struct { const char* name; float scale; } clips[CLIP_COUNT] = {
    {"walk", 560}, {"jump", 380}, {"run", 560}, {"clock", 0},
};
enum { CLOCK = CLIP_COUNT - 1 };

static const float cream[4] = {1, 0.9f, 0.72f, 1};
static wb_mesh_t* text;

static wb_sprite_t* dino;
static wb_image_t skin;
static wb_blaster_t* debris;
static wb_blaster_t* rain;
static int clip;
static bool clock_exploded;

static wb_blaster_t* new_effect(int capacity, float life, float size_scale, float bounciness) {
    wb_blaster_t* effect = wb_blaster_alloc(capacity);
    if (!effect) return NULL;
    wb_blaster_settings_t* settings = wb_blaster_settings(effect);
    settings->life = life;
    settings->size_scale = size_scale;
    settings->gravity.y = -900;
    settings->floor_position.y = SCENE_GROUND;
    settings->floor_normal.y = 1;
    settings->floor_bounciness = bounciness;
    settings->floor_roughness = 0.9f;
    settings->ease_out = true;
    return effect;
}

bool load_scene(const char* json) {
    free_scene();
    text = wb_mesh_alloc();
    dino = wb_sprite_alloc();
    debris = new_effect(5000, 3, 3.5f, 0.7f);
    rain = new_effect(1000, 0.6f, 1.6f, 0.35f);
    if (!text || !debris || !rain || !wb_sprite_load(dino, json)) return false;
    wb_blaster_add_rain(rain, wb_point(0, SCENE_HEIGHT),
                        wb_point(SCENE_WIDTH, SCENE_HEIGHT), 1000);
    select_clip(0);
    return true;
}

void free_scene(void) {
    if (text) text = wb_mesh_free(text);
    if (dino) dino = wb_sprite_free(dino);
    debris = wb_blaster_free(debris);
    rain = wb_blaster_free(rain);
    skin = (wb_image_t){0};
}

void set_skin(wb_image_t image) {
    skin = image;
}

float select_clip(int index) {
    clip = index;
    if (is_clock()) {
        if (!is_raining()) toggle_rain();
        return 0;
    }
    // The base layout puts the bones in place and the clip moves them from there.
    wb_sprite_reset_animation_selection(dino, "Base Layout");
    wb_sprite_add_animation_selection(dino, clips[clip].name, 0);
    wb_sprite_set_scale(dino, clips[clip].scale);
    return wb_sprite_get_animation_length(dino, clips[clip].name);
}

bool is_clock(void) { return clip == CLOCK; }

// Minutes, seconds and hundredths, rebuilt from nothing every frame.
static wb_mesh_t* clock_at(float time) {
    int hundredths = (int)(time * 100);
    char digits[32];
    snprintf(digits, sizeof(digits), "%d:%02d.%02d", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);

    // Letters differ in width, so centre each in a slot to keep the text still.
    const float wide = text_width(TEXT_CLOCK, "0"), narrow = wide * 0.45f;
    float width = 0;
    for (const char* c = digits; *c; ++c) width += *c >= '0' && *c <= '9' ? wide : narrow;

    wb_point_t pen = {-width / 2, 0};
    wb_mesh_begin_compiling(text);
    for (const char* c = digits; *c; ++c) {
        const char letter[] = {*c, 0};
        float slot = *c >= '0' && *c <= '9' ? wide : narrow;
        float margin = (slot - text_width(TEXT_CLOCK, letter)) / 2;
        add_text(TEXT_CLOCK, text, letter, wb_point(pen.x + margin, pen.y), cream);
        pen.x += slot;
    }
    wb_mesh_end_compiling(text);
    return text;
}

wb_mesh_t* subject_at(float time) {
    if (is_clock()) return clock_at(time);
    wb_sprite_set_time(dino, time);
    return wb_sprite_render_to_mesh(dino);
}

// The sprite is one unit square with its feet at (0.5, 0.14). The clock is
// centred on its own origin and hangs in the air.
wb_point_t subject_lower_left(void) {
    if (is_clock()) return wb_point(SCENE_WIDTH / 2, SCENE_HEIGHT * 0.42f);
    float scale = clips[clip].scale;
    return wb_point(SCENE_WIDTH / 2 - 0.5f * scale, SCENE_GROUND - 0.14f * scale);
}

wb_image_t subject_image(void) { return is_clock() ? text_image(TEXT_CLOCK) : skin; }
float shadow_radius(void) { return is_clock() ? 0 : clips[clip].scale * 0.36f; }

// Debris left over from the other scene does not hide this one.
bool is_exploding(void) {
    return clock_exploded == is_clock() && wb_blaster_particle_count(debris) > 0;
}

void explode(float time) {
    if (is_exploding()) return;
    clock_exploded = is_clock();
    const wb_burst_t burst = {.resolution = is_clock() ? 110 : 80, .speed = 350, .centre = {0.5f, 0.2f}};
    wb_blaster_remove_cannons(debris);
    wb_blaster_add_mesh(debris, subject_at(time), subject_image(), subject_lower_left(), burst);
    wb_blaster_launch(debris);
}

bool is_raining(void) {
    return wb_blaster_settings(rain)->launches_per_second > 0;
}

void toggle_rain(void) {
    wb_blaster_settings(rain)->launches_per_second = is_raining() ? 0 : 300;
}

void advance_effects(float time, float delta) {
    wb_blaster_advance_time(debris, delta);
    wb_blaster_advance_time(rain, delta);
    if (is_exploding() || wb_blaster_particle_count(rain) == 0) return;

    wb_matrix_t placement = wb_matrix_identity();
    placement.m41 = subject_lower_left().x;
    placement.m42 = subject_lower_left().y;
    const wb_bounce_t splash = {
        .bounciness = 0.3f, .end_immortality = true, .resolution = is_clock() ? 80 : 20
    };
    wb_collision_bounce_off_mesh(rain, NULL, subject_at(time), subject_image(), &placement, splash);
}

wb_blaster_t* scene_debris(void) { return debris; }
wb_blaster_t* scene_rain(void) { return rain; }
