# Red dinosaur preview

Open `red-dino.html` locally or copy it to another computer. It contains the
red texture, dictionary rig, WithBones WebAssembly and viewer code. Walk, jump
and run loop. Dragging the timeline pauses playback.

## Build and serve

From the WithBones repository root, initialize libr and build with GNU Make,
`patch`, Python 3 and Emscripten (tested with 7.0.5). The Makefile uses the local
`viewer/.emsdk` if available, otherwise it looks for `emcc` on PATH.

```sh
git submodule update --init
make -C viewer
make -C viewer serve
```

Visit http://127.0.0.1:8765/ or forward port 8765 via SSH. To use another
port, run `make -C viewer serve PORT=8766`. The build also produces
`viewer/red-dino.html` for offline viewing. Both outputs are ignored by Git.

## Dinosaur fixture

`assets/dino.sand` is a serialized WithBones layer dictionary. Load the text
with `R_String_objectize` and pass the dictionary to
`WithBones_Sprite_Layer_fromWhit`. The original positional version 3 file is
kept in `fixtures/dino-v3.sand` for comparison. Only the dictionary file and
red texture are used by the viewer. Both source assets came from Super
Cavemen (`IslandOfBones/Art/sprites`).

The root is `Main Constructor`. The 19 layers include 223 active keyframes
and four tracks per layer. The viewer combines the one-second `Base Layout`
with `walk` (2 s), `jump` (1 s) or `run` (2 s). Each track stores its own
length. The viewer handles looping so the end pose can be sampled directly.
The original aspect ratio is 1 by 1. The conversion preserved leading spaces
in layer names and copied decimal values without rounding them through %g.

## Scope

WithBones evaluates the pose and emits triangles. Canvas 2D maps the red
texture directly onto each triangle.

The atlas root has `hidden='1'` so it supplies transforms without drawing
the whole texture. The sprite API orders the visible layers and generates
the mesh. The viewer sets `WITHBONES_MESH_ONLY` to omit the sprite's native
texture and drawing functions from the WebAssembly build.
