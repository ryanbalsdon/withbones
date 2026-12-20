# WithBones

A 2D animation library. Now with bones!

WithBones grew out of the animation system in Super Cavemen. Start with
[WithBones_Sprite.h](include/WithBones_Sprite.h) for loading, animating and
drawing a sprite. The [Canvas 2D viewer](viewer/README.md) uses the same
API as native clients.

## Sample a pose

Given the text of [dino.sand](viewer/assets/dino.sand), the following code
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

## Build and test

On Linux, install Clang, GNU Make, `patch` and desktop OpenGL development headers
(including GLX). From the repository root, run

```sh
git submodule update --init
make
make test
```

The static archive `build/libwithbones.a` includes the pinned libr sources.
The build patches a temporary copy of `R_String.c` to free the dictionary
parser’s scratch strings. The submodule stays unchanged.
Use `-Iinclude -Ilibr/include` when compiling and link the archive followed
by `-lGL -lm` on Linux. Run `make clean` to remove build outputs.

Each C file in `Sprite/test` and `Tools/test` builds as a separate Unity
suite. FFF simulates failed dictionary writes in the keyframe failure
suite. The other suites use the real dictionary, including the test that
loads the viewer’s dinosaur and samples its walk animation.

Run a subset by matching a case-sensitive part of the suite filename.

```sh
make test TEST=Keyframe  # Real dictionary and simulated failures
make test TEST=FFF       # Simulated failures only
make test TEST=Layer     # Layer tests
```

The tests exercise the sprite API, animation, layers, mesh data and matrix
math. Native texture loading and on-screen drawing need a current desktop
OpenGL compatibility context with vertex and texture coordinate arrays
enabled. They are outside the automated test suite.
The original game's versioned sprite file loader is outside this extraction.

## License

WithBones code is GPL-3.0-or-later. See COPYING and the notices in individual
files. SOIL, libr, Unity and FFF retain their own notices.
