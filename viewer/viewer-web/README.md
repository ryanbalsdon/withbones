# Red dinosaur preview

Open `red-dino.html` locally or copy it to another computer. It contains the
red texture, JSON rig, WithBones WebAssembly and viewer code. Walk, jump
and run loop. Dragging the timeline pauses playback. Explode (or X) blows the
dinosaur into particles and Rain (or R) bounces drops off it. Clock shows the time
since you chose it, in the rain. It never ends, so it has no timeline.

## Build and serve

From the WithBones repository root, initialize the submodules and build with GNU Make,
Python 3 and Emscripten (tested with 7.0.5). The Makefile uses the local
`viewer/viewer-web/.emsdk` if available, otherwise it looks for `emcc` on PATH.

```sh
git submodule update --init
make serve
```

Open the address it prints. With Tailscale running, that works from any device
in the tailnet. Otherwise the viewer is only available on this machine. Use
`make serve PORT=8766` for another port, or `make serve BIND=127.0.0.1` to stay
local. To build without serving, run `make -C viewer/viewer-web`. That also produces
`viewer/viewer-web/red-dino.html` for offline viewing. Both outputs are ignored by Git.

## Dinosaur fixture

`../viewer-shared/assets/dino.json` is a WithBones layer in JSON. Pass the text to
`WithBones_Sprite_load`. The original positional version 3 file is
kept in `../viewer-shared/fixtures/dino-v3.sand` for comparison. Only the JSON file and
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
texture directly onto each triangle, and draws particles as circles.

The layout, clips and effects are in `viewer-shared/scene.c`, shared with the native
viewer. The browser decodes the texture, so `view.js` copies its pixels into
WebAssembly for the effects to sample.

The atlas root has `"hidden": 1` so it supplies transforms without drawing
the whole texture. The sprite API orders the visible layers and generates
the mesh. The viewer sets `WITHBONES_MESH_ONLY` to omit the sprite's native
texture and drawing functions from the WebAssembly build.
