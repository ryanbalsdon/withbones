# WithBones

A 2D animation library. Now with bones!

WithBones grew out of the animation system in Super Cavemen. Start with
[WithBones_Sprite.h](include/WithBones_Sprite.h) for loading, animating and
drawing a sprite. The [OpenGL viewer](viewer/viewer-gl/viewer.c) shows how a
native program uses it, and the [web viewer](viewer/viewer-web/README.md) draws the
same sprite on a Canvas 2D.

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
them. Both viewers use them for the explosion and rain in
[viewer/viewer-shared/scene.c](viewer/viewer-shared/scene.c).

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

The static archive `build/libwithbones.a` includes yyjson, which is pinned as a
submodule. Use `-Iinclude` when compiling and link the archive followed by
`-lGL -lm` on Linux. Run `make clean` to remove build outputs.

Each C file in a `test` folder builds as a separate Unity suite. They use the real JSON library and include tests that load, save and
animate the viewer’s dinosaur.

Run a subset by matching a case-sensitive part of the suite filename.

```sh
make test TEST=Keyframe  # Keyframe tests
make test TEST=Layer     # Layer tests
```

The tests exercise the sprite API, animation, layers, mesh data, software
rendering, particles, collision and matrix math. Native texture loading and on-screen drawing need a current desktop
OpenGL compatibility context with vertex and texture coordinate arrays
enabled. They are outside the automated test suite.
The original game's versioned sprite file loader is outside this extraction.

## Run the native viewer

```sh
make viewer-gl
```

This opens the red dinosaur in a window, drawn with the library's own OpenGL
code. It needs GLFW 3 and pkg-config (`brew install glfw pkg-config` on a Mac).
Press 1, 2 or 3 to walk, jump or run,
Space to play or pause, Left and Right to step a frame, and Esc to quit. Drag
the timeline to scrub. Press X to blow the dinosaur up and R to make it rain.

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
files. SOIL, yyjson, Unity and FFF retain their own notices.
