# WithBones

A 2D animation library. Now with bones!

WithBones grew out of the animation system in Super Cavemen. Start with
[sprite.h](include/withbones/sprite.h) for loading, animating and
drawing a sprite. Then read [stage.c](viewer/stage.c), which shows how a program uses
the library to draw one in a window.

## Find your way around

- `include` has the public headers, which are all a program needs.
- `src` is the library, with a folder for each part and its tests. Drawing with
  OpenGL is in `src/opengl.c`. Private headers are in `src/include`.
- `viewer` checks a sprite, shows it and saves pictures of it, from the command line. It has
  the example sprite, and only uses the public headers.
- `editor` makes sprites and animations. It only uses the public headers too.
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
  wb_sprite_reset_animation_selection(sprite, "walk");
  wb_sprite_set_time(sprite, 0.5f);
  wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
  int count = wb_mesh_vertex_count(mesh);
  wb_sprite_free(sprite);
  return count;
}
```

A sprite's layout says where each of its pieces goes, and animations move them from
there. Pass `NULL` instead of `"walk"` to play nothing and see only the layout.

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
them.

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
leaves the sprite unchanged if the text is invalid. [json.c](src/sprite/json.c)
shows what is in a file. A key that does not belong there makes the text invalid, so that
a spelling mistake is not missed. `wb_sprite_get_load_error` says what is wrong and where:

```c
if (!wb_sprite_load(sprite, text)) puts(wb_sprite_get_load_error(sprite));
// animation "wave": layer "hand": keyframes[3]: "time" should be a number, not text
```

`wb_sprite_save`
writes into a buffer you supply and returns the length, or 0 on failure. See
[sprite.h](include/withbones/sprite.h) for how much room to allow.

Each call makes one temporary allocation for the JSON document. For loading it
is about 13 times the length of the text. The loaded sprite allocates its own
layers, animations and keyframes.

A file names the image it was cut from and gives its size, because the places in it are pixels of
that image. The sprite turns them into ratios, so it can be drawn with a copy of any size.
Nothing loads the image for you. `wb_sprite_get_image_file` returns its path, which starts from
the folder of the sprite's file.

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
animate the example dinosaur.

Run a subset by matching a case-sensitive part of the suite filename.

```sh
make test TEST=animation  # Animation tests
make test TEST=layer      # Layer tests
```

The tests exercise the sprite API, animation, layers, mesh data, software
rendering, fonts, particles, collision, matrix math and textures. The texture and drawing tests use stand-ins for OpenGL's functions, so
they need no window. How things look on a real graphics card is not tested.
The original game's versioned sprite file loader is outside this extraction.

## Check a sprite

The viewer, `withbones`, is a command-line tool for checking a sprite's file, for people and
for programs that write them. It needs GLFW 3.4 or later, zlib and pkg-config (`brew install glfw pkg-config` on
a Mac, which has zlib), and Clang 19 or later for C23's `#embed`.

```sh
make viewer
./build/viewer/withbones viewer/assets/dino.json --info                     # check the file, and list what is in it
./build/viewer/withbones viewer/assets/dino.json --save rest.png            # save a picture of it
./build/viewer/withbones viewer/assets/dino.json --animation walk --time 0.5 --save walk.png
./build/viewer/withbones viewer/assets/dino.json --animation walk           # play it in the terminal or a window
./build/viewer/withbones viewer/assets/dino.json --animation walk --window  # play it in a window
./build/viewer/withbones viewer/assets/dino.json viewer/assets/dino_red.png # use another image
```

`--info` lists the animations, then the layers, each indented under its parent, and then the order they
are drawn in. With `--animation walk --time 0.5` that is the order at that time. If the file has a problem it says where:

```
viewer/assets/dino.json: animation "walk": "lenght" does not belong here. These do: name, length, looping, layers
```

`--save` writes a PNG with a transparent background. It draws with OpenGL but opens no window. On
Linux it does not need a screen either. Every picture of a sprite has the same scale and place, so they
can be compared. Both come from its layout, so an animation that moves far outside it is cut off.
It says so when that happens, and which margin has room for everything.
`--margin 2` leaves more room: twice the sprite's own size on each side.
`--size 1440` saves a picture 1440 pixels wide and high, instead of 800.

Without `--info` or `--save` it shows the sprite in the terminal itself, which also works over ssh. An
animation plays until a key is pressed. The terminal has to know
[kitty's graphics protocol](https://sw.kovidgoyal.net/kitty/graphics-protocol), as Kitty, Ghostty and Rex
do. In others, and inside tmux, it opens a window. `--window` always does. Large pictures play with fewer
frames a second: `--size 400` is smoother than the usual 600, and `--size 800` is sharper.

`--help` lists the options. `--help-skill` is for AI agents: it explains the whole file format and
how to cut, lay out and animate a sprite well. It is also in [help_skill.md](viewer/help_skill.md),
and is written as a skill file, so it can be saved as one.

The viewer ends with 0 if everything worked, 1 if a file has a problem, and 2 if the command does.
Problems are printed on stderr.

Everything it needs is inside the one file, apart from the GLFW, OpenGL and zlib libraries. To use it
anywhere, copy it to a folder on your path, such as with `cp build/viewer/withbones ~/.local/bin/`.

## Make a sprite

The editor, `wbedit`, cuts a picture into layers and animates them. It needs the same things
as the viewer.

```sh
make editor
./build/editor/wbedit viewer/assets/dino.json
```

That opens a sprite and the image it names. `wbedit --help` shows what else it can open.

Its fonts, icons and example are inside the program, so it can be copied to another folder too.

Or use it on a web page, with Python 3 and Emscripten (tested with 7.0.5). Install that with
`sudo pacman -S emscripten` on Arch, then log in again so that `emcc` is on your path, or with
`brew install emscripten` on a Mac.

```sh
make serve
```

There it opens your files and saves by downloading them. This prints the address and
serves the editor until you press Ctrl-C. With Tailscale running, any device in the tailnet can
open it (using `http://`, not `https://`). Otherwise only this machine can. Set `BIND` or
`PORT` to choose for yourself, such as `make serve BIND=127.0.0.1 PORT=8766`. The page is
one file, `build/web/index.html`, so it also opens without a server.

It works with fingers on a phone too. There the panels take turns in one sheet, and tapping an open
tab closes it. Two fingers pan and zoom, and holding a layer in the list picks it up.

Both run the same code. On the web, Emscripten turns the library's OpenGL calls into WebGL.

It has three modes, in the order that a sprite is made.

1. **Cut** (1): press New piece, then drag a box around a part of the picture or click a
   loose one. Drag the corners to fit.
2. **Layout** (2): put the pieces where they go. In the list, drag an arm onto the torso to
   make it move with it, then put its pivot on the shoulder. Every animation starts from this.
3. **Animate** (3): make an animation, pick a time and drag a piece. That makes a keyframe.
   Drag keyframes along the timeline to change when they happen.

Press F1 for the shortcuts. The panel on the right has the exact numbers, the easing and
what each corner follows. A sprite opened without its picture looks for one beside it.

The sprite on screen is a `wb_sprite_t` drawn by the library, so it looks the same in your
program. The buttons and icons are sprites too. See [skin.c](editor/skin.c).
[edit.h](include/withbones/edit.h) has the functions that change a sprite.

## License

WithBones code is GPL-3.0-or-later. See [LICENSE](LICENSE). yyjson, stb and Unity keep their
own licenses. The logo uses Titan One under the [SIL Open Font License](viewer/assets/TitanOne-OFL.txt), and the
editor uses Fira Sans under [the same one](editor/assets/FiraSans-OFL.txt).
