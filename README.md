# WithBones

A 2D animation library. Now with bones!

WithBones grew out of the animation system in Super Cavemen. Start with
[WithBones_Sprite.h](include/WithBones_Sprite.h) for loading, animating and
drawing a sprite. The demo shows how a program uses it. It runs in a
[native window](viewer/viewer-gl/viewer.c) with OpenGL and in a
[web page](viewer/viewer-web/README.md) with WebGL. Both show the same screen, built
by [viewer/viewer-shared/interface.c](viewer/viewer-shared/interface.c).

## Find your way around

- `include` has the public headers, which are all a program needs.
- `src` is the library, with a folder for each part and its tests. Its private
  headers are in `src/include`.
- `viewer` is the demo. It only uses the public headers.
- `vendor` has other people's code, as submodules.

## Sample a pose

Given the text of [dino.json](viewer/viewer-shared/assets/dino.json), the following code
builds a mesh without a graphics context.

```c
#include "WithBones_Sprite.h"

int vertex_count(const char* text) {
    WithBones_Sprite* sprite = WithBones_Sprite_alloc();
    if (!WithBones_Sprite_load(sprite, text)) {
        WithBones_Sprite_free(sprite);
        return 0;
    }
    WithBones_Sprite_resetAnimationSelection(sprite, "Base Layout");
    WithBones_Sprite_addAnimationSelection(sprite, "walk", 0);
    WithBones_Sprite_setTime(sprite, 0.5f);
    WithBones_Sprite_Mesh* mesh = WithBones_Sprite_renderToMesh(sprite);
    int count = WithBones_Sprite_Mesh_vertexCount(mesh);
    WithBones_Sprite_free(sprite);
    return count;
}
```

The sprite evaluates its tracks when drawing or generating a mesh. It owns
the returned mesh and its position and UV buffers. Copy the buffers before
generating another pose if you need to keep them.

## Blow it apart

[WithBones_ParticleBlaster.h](include/WithBones_ParticleBlaster.h) stamps a
sprite's current pose or an image into coloured particles.

```c
WithBones_ParticleBlaster* debris = WithBones_ParticleBlaster_alloc(5000);
WithBones_ParticleBlaster_settings(debris)->gravity.y = -900;

WithBones_ParticleBlaster_Burst burst = {.resolution = 80, .speed = 350, .centre = {0.5f, 0.2f}};
WithBones_ParticleBlaster_addSprite(debris, sprite, lowerLeft, burst);
WithBones_ParticleBlaster_launch(debris);

// Every frame
WithBones_ParticleBlaster_advanceTime(debris, seconds);
WithBones_ParticleBlaster_render(debris, texture);
```

[WithBones_Collision.h](include/WithBones_Collision.h) uses the same stamps to
find where sprites, textures and particles touch, and to bounce particles off
them. Both viewers use them for the explosions and rain in
[viewer/viewer-shared/scene.c](viewer/viewer-shared/scene.c).

## Write with it

[WithBones_Font.h](include/WithBones_Font.h) draws a TrueType font into one
image, then turns text into a mesh that wears it. It never allocates: the font
lives in memory you supply. Text is cheap enough to rebuild every frame.

```c
static unsigned char memory[1 << 20];
WithBones_Font* font = WithBones_Font_bake(memory, sizeof(memory), ttf, 48, NULL);
WithBones_Texture_loadImage(texture, WithBones_Font_getImage(font));

// Every frame
const float white[4] = {1, 1, 1, 1};
WithBones_Sprite_Mesh_beginCompiling(mesh);
WithBones_Font_addText(font, mesh, "Hello", 48, baseline, white, NULL);
WithBones_Sprite_Mesh_endCompiling(mesh);
WithBones_Sprite_Mesh_renderWithTexID(mesh, WithBones_Texture_getID(texture));
```

Pass the mesh and the font's image to `WithBones_ParticleBlaster_addMesh` to blow
the text up, or to `WithBones_Collision_bounceOffMesh` to bounce things off it.
To hang text from a bone, pass the layer's matrix in place of the last `NULL`.

Use the TTF files from [Google Fonts](https://fonts.google.com), not the WOFF2
ones it sends to browsers. For a variable font, use the files in the download's
`static` folder, because only the default style of the variable file is shown.

## Load and save

Sprites are stored as JSON. `WithBones_Sprite_load` parses text from memory and
leaves the sprite unchanged if the text is invalid. `WithBones_Sprite_save`
writes into a buffer you supply and returns the length, or 0 on failure. See
[WithBones_Sprite.h](include/WithBones_Sprite.h) for how much room to allow.

Each call makes one temporary allocation for the JSON document. For loading it
is about 13 times the length of the text. The loaded sprite allocates its own
layers, animations and keyframes.

## Build and test

On Linux, install Clang, GNU Make and desktop OpenGL development headers
(including GLX). From the repository root, run

```sh
git submodule update --init
make
make test
```

The static archive `build/libwithbones.a` includes yyjson and stb_truetype, which are pinned as
submodules. Use `-Iinclude` when compiling and link the archive followed by
`-lGL -lm` on Linux. Run `make clean` to remove build outputs.

Each C file in a `test` folder builds as a separate Unity suite. They use the real JSON library and include tests that load, save and
animate the viewer’s dinosaur.

Run a subset by matching a case-sensitive part of the suite filename.

```sh
make test TEST=Keyframe  # Keyframe tests
make test TEST=Layer     # Layer tests
```

The tests exercise the sprite API, animation, layers, mesh data, software
rendering, fonts, particles, collision, matrix math and the demo's buttons. Native texture loading and on-screen drawing need a current desktop
OpenGL compatibility context with vertex and texture coordinate arrays
enabled. They are outside the automated test suite.
The original game's versioned sprite file loader is outside this extraction.

## Run the native viewer

```sh
make viewer-gl
```

This opens the demo in a window, drawn with the library's own OpenGL code. It
needs GLFW 3 and pkg-config (`brew install glfw pkg-config` on a Mac).

Click the buttons and drag the timeline, or use the keys. Press 1, 2 or 3 to walk,
jump or run, 4 for the clock in the rain, X to explode and R for rain. Space plays or
pauses, Left and Right step a frame, and Esc quits.

## Run the web viewer

```sh
make serve
```

This builds the web viewer, prints its address and serves it until you press Ctrl-C.
With Tailscale running, it listens only on this machine's Tailscale address, so
any device in the tailnet can open it (using `http://`, not `https://`).
Otherwise it listens on `127.0.0.1`. Override either setting if needed:

```sh
make serve PORT=8766
make serve BIND=127.0.0.1  # this machine only
```

Building needs Emscripten. See the [web viewer README](viewer/viewer-web/README.md).

## License

WithBones code is GPL-3.0-or-later. See COPYING and the notices in individual
files. SOIL, yyjson, stb, Unity and FFF retain their own notices. The viewers'
clock uses Titan One under the [SIL Open Font License](viewer/viewer-shared/assets/TitanOne-OFL.txt).
