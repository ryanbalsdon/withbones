# WithBones

A 2D animation library. Now with bones!

WithBones grew out of the animation system in Super Cavemen. Start with
`include/WithBones_Sprite_AnimationController.h` for playback and
`include/WithBones_Sprite_Layer.h` for hierarchical transforms and mesh generation.

## Build and test

On Linux, install Clang, GNU Make and desktop OpenGL development headers
(including GLX). From the repository root, run

```sh
git submodule update --init
make
make test
```

The static archive `build/libwithbones.a` includes the pinned libr sources.
Use `-Iinclude -Ilibr/include` when compiling and link the archive followed
by `-lGL -lm` on Linux. Run `make clean` to remove build outputs.

The tests cover animation, layers, mesh data and matrix math. Live OpenGL
drawing and texture loading require a graphics context and are untested.
The original game's versioned sprite file loader is outside this extraction.

## License

WithBones code is GPL-3.0-or-later. See COPYING and the notices in individual
files. SOIL and libr retain their own notices.
