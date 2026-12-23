// What both viewers show: a red dinosaur or a clock, and the effects on them.
// Nothing here draws or needs OpenGL. Each viewer does that in its own way.

#ifndef VIEWER_SCENE_H
#define VIEWER_SCENE_H

#include <withbones/blaster.h>
#include <withbones/sprite.h>

// Scene units, with y pointing up.
#define SCENE_WIDTH 1200
#define SCENE_HEIGHT 810
#define SCENE_CLOCK_HEIGHT 250
#define SCENE_GROUND (SCENE_HEIGHT * 0.16f)

enum { CLIP_COUNT = 4 }; // walk, jump, run and clock

// Takes the sprite's JSON. Load the text first.
bool load_scene(const char* json);
// The dinosaur's texture, for the effects. The pixels are borrowed until free_scene.
void set_skin(wb_image_t image);
void free_scene(void);

// Returns the clip's length in seconds, or 0 for the clock because it never ends.
// Choosing the clock also starts the rain.
float select_clip(int index);
bool is_clock(void);

// The dinosaur's pose or the clock's text at a time in the clip. Draw it at
// subject_lower_left with subject_image, but not while its debris is in the air.
wb_mesh_t* subject_at(float time);
wb_point_t subject_lower_left(void);
wb_image_t subject_image(void);
bool is_exploding(void);
// Half the width of the shadow on the ground, or 0 for none.
float shadow_radius(void);

void explode(float time);
bool is_raining(void);
void toggle_rain(void);
void advance_effects(float time, float delta);
wb_blaster_t* scene_debris(void);
wb_blaster_t* scene_rain(void);

#endif
