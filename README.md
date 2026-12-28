# WithBones

A 2D animation library. Now with bones!

WithBones grew out of the animation system in Super Cavemen. Start with
[sprite.h](include/withbones/sprite.h) for loading, animating and
drawing a sprite. Then read [demo.c](viewer/demo.c), which shows how a program uses
the library. A dinosaur walks in the rain, and the drops bounce off it.

## Find your way around

- `include` has the public headers, which are all a program needs.
- `src` is the library, with a folder for each part and its tests. Drawing with
  OpenGL is in `src/opengl.c`. Private headers are in `src/include`.
- `viewer` has the demo and its assets. It only uses the public headers.
- `vendor` has other people's code, as submodules.

## Sample a pose

Given the text of [dino.json](viewer/assets/dino.json), the following code
builds a mesh without a graphics context.

```c
#include <withbones/sprite.h>

int vertex_count(const char* text)
{
  wb_sprite_t* sprite = wb_sprite_alloc();
  if (!wb_sprite_load(sprite, text))
  {
    wb_sprite_free(sprite);
    return 0;
  }
  wb_sprite_reset_animation_selection(sprite, "Base Layout");
  wb_sprite_add_animation_selection(sprite, "walk", 0);
  wb_sprite_set_time(sprite, 0.5f);
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  int count = wb_mesh_vertex_count(mesh);
  wb_sprite_free(sprite);
  return count;
}
```

The sprite works out its pose when drawing or generating a mesh. It owns
the returned mesh and its position and UV buffers. Copy the buffers before
generating another pose if you need to keep them.

## Blow it apart

[blaster.h](include/withbones/blaster.h) stamps a
sprite's current pose or an image into coloured particles.

```c
wb_blaster_t* debris = wb_blaster_alloc(5000);
wb_blaster_settings(debris)->gravity.y = -900;

wb_burst_t burst = {.resolution = 80, .speed = 350, .centre = {0.5f, 0.2f}};
wb_blaster_add_sprite(debris, sprite, texture, lower_left, burst);
wb_blaster_launch(debris);

// Every frame
wb_blaster_advance_time(debris, seconds);
wb_blaster_render(debris, texture);
```

[collision.h](include/withbones/collision.h) uses the same stamps to
find where sprites, textures and particles touch, and to bounce particles off
them. The rain in [demo.c](viewer/demo.c) does this.

## Write with it

[font.h](include/withbones/font.h) draws a TrueType font into one
image, then turns text into a mesh that wears it. It never allocates: the font
lives in memory you supply. Text is cheap enough to rebuild every frame.

```c
static unsigned char memory[1 << 20];
wb_font_t* font = wb_font_bake(memory, sizeof(memory), ttf, 48, NULL);
wb_texture_load_image(texture, wb_font_get_image(font));

// Every frame
const wb_colour_t white = {1, 1, 1, 1};
wb_mesh_remove_vertices(mesh);
wb_font_add_text(font, mesh, "Hello", 48, baseline, white, NULL);
wb_mesh_render_with_tex_id(mesh, wb_texture_get_id(texture));
```

Pass the mesh and the font's image to `wb_blaster_add_mesh` to blow
the text up, or to `wb_collision_bounce_off_mesh` to bounce things off it.
To hang text from a bone, pass `wb_layer_get_matrix` in place of the last `NULL`.

Use the TTF files from [Google Fonts](https://fonts.google.com), not the WOFF2
ones it sends to browsers. For a variable font, use the files in the download's
`static` folder, because only the default style of the variable file is shown.

## Load and save

Sprites are stored as JSON. `wb_sprite_load` parses text from memory and
leaves the sprite unchanged if the text is invalid. `wb_sprite_save`
writes into a buffer you supply and returns the length, or 0 on failure. See
[sprite.h](include/withbones/sprite.h) for how much room to allow.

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

Run `make format` to format the C code. It needs clang-format 23, which reads the
style from `.clang-format`.

Each C file in a `test` folder builds as a separate Unity suite. They use the real JSON library and include tests that load, save and
animate the demo’s dinosaur.

Run a subset by matching a case-sensitive part of the suite filename.

```sh
make test TEST=animation  # Animation tests
make test TEST=layer      # Layer tests
```

The tests exercise the sprite API, animation, layers, mesh data, software
rendering, fonts, particles, collision, matrix math and textures. The texture and drawing tests use stand-ins for OpenGL's functions, so
they need no window. How things look on a real graphics card is not tested.
The original game's versioned sprite file loader is outside this extraction.

## Run the demo

In a window, with GLFW 3 and pkg-config (`brew install glfw pkg-config` on a Mac):

```sh
make demo
```

On a web page, with Emscripten (tested with 7.0.5) and Python 3:

```sh
make serve
```

This prints the page's address and serves it until you press Ctrl-C. With Tailscale
running, any device in the tailnet can open it (using `http://`, not `https://`).
Otherwise only this machine can. Set `BIND` or `PORT` to choose for yourself, such as
`make serve BIND=127.0.0.1 PORT=8766`.

Both run the same code. On the web, Emscripten turns the library's OpenGL calls into
WebGL. The page is one file, `build/web/index.html`, so it also opens without a server.

## License

WithBones code is GPL-3.0-or-later. See COPYING and the notices in individual
files. SOIL, yyjson, stb, Unity and FFF retain their own notices. The demo's
title uses Titan One under the [SIL Open Font License](viewer/assets/TitanOne-OFL.txt).
