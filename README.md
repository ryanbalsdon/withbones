# With Bones

A 2D animation library. With bones!

**[Try the editor in your browser](https://ryanbalsdon.github.io/withbones/)**. There is nothing to install, and it works on a phone too.

<p align="center"><img src="samples/bonecurl.webp" width="200" alt="A skeleton flexes its arm while a spark of light flies around and through its ribs"></p>

## What is this?

With Bones is a 2D animation system with skeletal mesh deformations and interpolated keyframes that exports triangle meshes for any graphics system.

That means With Bones brings a drawing to life. You cut one picture into pieces, such as a head, a body and two arms, and put them back together like a paper puppet. Each piece has a bone, so when an arm turns its hand goes along. Animations are a few poses at certain times, and WithBones fills in the rest.

That means one small picture and one readable JSON file, instead of a new drawing for every frame. The motion is smooth at any speed, and you can change it without drawing anything again.

There are three parts:

- **`wbedit`**, a human-focused editor for making sprites and animations, on a desktop or a web page.
- **`withbones`**, an agent-focused command that checks a sprite, plays it and saves pictures of it.
- **A C library** that loads a sprite and draws it in your own program.

It is built for:

- **Artists** who want to animate a character they have already drawn.
- **Engineers** who want animated characters in a game or an app without taking on an engine. The library is plain C with few allocations, and free to use in commercial programs. It draws with OpenGL, or gives you triangles to draw yourself.
- **AI agents**, which can write a sprite's file, look at pictures of the result and fix it. Give it `withbones --help-skill`.

It grew out of the animation system in a 2012 iOS game called Super Cavemen.

## For artists

<p align="center"><img src="samples/sunbinder.webp" width="100%" alt="A magician flying backwards throws a ball of fire at the missile in pursuit"></p>

### Try it first

[Open the editor](https://ryanbalsdon.github.io/withbones/) in a browser, and drop a picture or a sprite on it. Your files stay on your device. The rest of this section is for running it, and the `withbones` command, on your own computer.

### Get the tools

You need Clang 19 or later, GNU Make, GLFW 3.4 or later, zlib and pkg-config. On a Mac, `brew install glfw pkg-config` adds what is missing from Apple's developer tools. On Linux you also need the development headers for OpenGL. Then run

```sh
git clone https://github.com/ryanbalsdon/withbones.git
cd withbones
git submodule update --init
make viewer editor
```

That makes two programs, `build/viewer/withbones` and `build/editor/wbedit`. Each has everything it needs inside, apart from the GLFW, OpenGL and zlib libraries. To use them from any folder, copy them to one on your path:

```sh
cp build/viewer/withbones build/editor/wbedit ~/.local/bin/
```

The examples below expect that.

### Make a sprite

Start from a PNG or JPEG with the pieces drawn apart from each other, on a transparent background if you can.

```sh
wbedit                                 # start blank and import everything later
wbedit character.png                   # start a sprite from a picture
wbedit samples/bonecurl_simple.json    # or open an example with only four pieces
```

The animations on this page were made this way. Open `samples/bonecurl.json`, `samples/sunbinder.json` or `samples/thegrind.json` to see how they were made.

The editor has three modes, in the order that a sprite is made.

1. **Cut** (1): press New piece, then drag a box around a part of the picture or click a loose one. Drag the corners to fit.
2. **Layout** (2): put the pieces where they go. In the list, drag an arm onto the torso to make it move with it, then put its pivot on the shoulder. Every animation starts from this.
3. **Animate** (3): make an animation, pick a time and drag a piece. That makes a keyframe. Drag keyframes along the timeline to change when they happen.

In the last two, a line shows the sprite's frame, which is the area that is meant to be seen and the size of saved pictures. Drag its edges, or type its size in the panel on the right when nothing is selected. The sprite stays where it is.

Press F1 for the shortcuts. The panel on the right has the exact numbers, the easing and what each corner follows. What you see is drawn by the library itself, so it looks the same in a program.

Saving makes a JSON file that names the picture, so keep the two together. You can swap in a picture of another size later (mipmaps or LOD), as long as it has the same proportions.

### Build the web page yourself

The [editor on the web](https://ryanbalsdon.github.io/withbones/) is built from the `main` branch. To build and serve your own copy, you need Python 3 and Emscripten (tested with 7.0.5). Install that with `sudo pacman -S emscripten` on Arch, or with `brew install emscripten` on a Mac.

```sh
make serve
```

### Play it and take pictures

```sh
withbones samples/bonecurl.json --animation idle            # play it in the terminal or a window
withbones samples/bonecurl.json --animation idle --window   # play it in a window
withbones samples/dino.json samples/dino_blue.png           # use another image
withbones samples/bonecurl.json --save rest.png             # save a picture of it
withbones samples/bonecurl.json --animation idle --time 2.4 --save pose.png
withbones samples/bonecurl.json --info                      # check the file, and list what is in it
```

It plays in the terminal itself, even over ssh, until you press a key. The terminal has to know [kitty's graphics protocol](https://sw.kovidgoyal.net/kitty/graphics-protocol), as Kitty, Ghostty and Rex do. In others, and inside tmux, it opens a GUI window.

While it plays, it loads the JSON file or the image again whenever you save one, and carries on from the same moment of the animation. If a file has a problem, it says so and keeps showing the last version that worked.

Problems are printed on stderr. It ends with 0 if everything worked, 1 if a file has a problem, and 2 if the command does. `--help` lists every option.

### Let an AI agent make one

`withbones --help-skill` explains the whole file format, and how to cut, lay out and animate a sprite well. Ask your agent to run it before it starts. It is also in [help_skill.md](viewer/help_skill.md), written as a skill file, so it can be saved as one. When the agent is done, open the sprite in `wbedit` to look it over and change what you like.

To check the work of an agent from a remote or headless (SSH only) environment, use `withbones` in a terminal that supports the kitty graphics protocol.

## For engineers

<p align="center"><img src="samples/thegrind.webp" width="100%" alt="A dwarf writes at a crowded workbench, and one of his drawings grows wings and flies away"></p>

### Build the library

On Linux, install Clang, GNU Make and the development headers for desktop OpenGL (including GLX). The library does not need GLFW or a new Clang. Then run

```sh
git clone https://github.com/ryanbalsdon/withbones.git
cd withbones
git submodule update --init
make
```

Compile your program with `-Iinclude`, and link `build/libwithbones.a` followed by `-lGL -lm`. On a Mac, use `-framework OpenGL -framework Foundation -framework CoreFoundation` instead. yyjson and stb are already in the archive.

The library can be compiled without OpenGL if you just want the triangle lists for a different graphics system like Vulkan, Metal, etc. Run `make MESH_ONLY=1`, which does not need OpenGL's headers, and link `build/mesh_only/libwithbones.a` without `-lGL`. Everything but the drawing functions still works, and textures only keep their pixels.

### Draw a sprite

You give the library the text of the sprite's file and the time. It does not open a window, keep a clock or start a thread.

```c
#include <withbones/sprite.h>

wb_sprite_t* sprite = wb_sprite_alloc();
if (!wb_sprite_load(sprite, text)) puts(wb_sprite_get_load_error(sprite));
wb_sprite_reset_animation_selection(sprite, "idle");
wb_sprite_set_scale(sprite, 256); // as if its whole image were 256 units wide

wb_texture_t* texture = wb_texture_alloc();
wb_texture_load(texture, "samples/bonecurl.png");

// Every frame
wb_sprite_set_time(sprite, seconds);
wb_sprite_render_at_point(sprite, texture, lower_left);

// At the end, while OpenGL is still there
wb_texture_free(texture);
wb_sprite_free(sprite);
```

Pass `NULL` instead of `"idle"` to play nothing and see only the layout, which is where the pieces are before an animation moves them.

It uses OpenGL's older fixed functions, and expects them to be set up like this:

```c
glEnable(GL_TEXTURE_2D);
glEnable(GL_BLEND);
glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); // colours are already multiplied by alpha
glEnableClientState(GL_VERTEX_ARRAY);
glEnableClientState(GL_TEXTURE_COORD_ARRAY);
```

[stage.c](viewer/stage.c) is a whole program's worth of this, with a window. For the web, Emscripten turns these calls into WebGL with `-sLEGACY_GL_EMULATION`, which is how the editor's page works.

### Or draw the triangles yourself

`wb_sprite_render_to_mesh` needs no graphics at all. Use it with your own renderer, or to work something out about a pose.

```c
wb_mesh_t* mesh = wb_sprite_render_to_mesh(sprite);
int count = wb_mesh_vertex_count(mesh); // three for each triangle
const wb_vertex_t* positions = wb_mesh_get_positions(mesh);
const wb_uv_t* uvs = wb_mesh_get_uvs(mesh);
const wb_colour_t* colours = wb_mesh_get_colours(mesh);
```

The sprite owns the mesh and reuses it. Copy what you need to keep before drawing another pose.

### Load and save

Sprites are stored as JSON. `wb_sprite_load` parses text from memory and leaves the sprite unchanged if the text is invalid. [json.c](src/sprite/json.c) shows what is in a file. A key that does not belong there makes the text invalid, so that a spelling mistake is not missed. `wb_sprite_get_load_error` says what is wrong and where:

```
animation "wave": layer "hand": keyframes[3]: "time" should be a number, not text
```

`wb_sprite_save` writes into a buffer you supply and returns the length, or 0 on failure. See [sprite.h](include/withbones/sprite.h) for how much room to allow.

Each call makes one temporary allocation for the JSON document. For loading it is about 13 times the length of the text. The loaded sprite allocates its own layers, animations and keyframes.

A file names the image it was cut from and gives its size, because the places in it are pixels of that image. The sprite turns them into ratios, so it can be drawn with a copy of any size. Nothing loads the image for you. `wb_sprite_get_image_file` returns its path, which starts from the folder of the sprite's file.

It can also have a frame, which is the width and height of the area that is meant to be seen. `withbones` uses it for the size of its pictures, and `wbedit` shows it. `wb_sprite_get_frame_size` returns it, or 0 by 0 if the file does not say. It is in pixels of the image as well, and starts at the image's upper left corner:

```json
"image": {"file": "hero.png", "size": [2048, 2048], "frame": [640, 360]}
```

[edit.h](include/withbones/edit.h) has the functions that look inside a sprite and change it, for programs like the editor.

### Blow it apart

[blaster.h](include/withbones/blaster.h) stamps a sprite's current pose or an image into coloured particles.

```c
wb_blaster_t* debris = wb_blaster_alloc(5000);
wb_blaster_settings(debris)->gravity.y = -900;

wb_burst_t burst = {.resolution = 80, .speed = 350, .centre = {0.5f, 0.2f}};
wb_blaster_add_sprite(debris, sprite, texture, lower_left, burst);
wb_blaster_launch(debris);

// Every frame
wb_blaster_advance_time(debris, seconds_passed);
wb_blaster_render(debris, texture);
```

[collision.h](include/withbones/collision.h) uses the same stamps to find where sprites, textures and particles touch, and to bounce particles off them. This can be used for special effects but is meant for fast almost-per-pixel collision detection between animated objects.

### Write with it

[font.h](include/withbones/font.h) draws a TrueType font into one image, then turns text into a mesh that wears it. It never allocates: the font lives in memory you supply. Text is cheap enough to rebuild every frame.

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

Pass the mesh and the font's image to `wb_blaster_add_mesh` to blow the text up, or to `wb_collision_bounce_off_mesh` to bounce things off it. To hang text from a bone, pass `wb_layer_get_matrix` in place of the last `NULL`.

Use the TTF files from [Google Fonts](https://fonts.google.com), not the WOFF2 ones it sends to browsers. For a variable font, use the files in the download's `static` folder, because only the default style of the variable file is shown.

## Contributing

### Find your way around

- `include` has the public headers, which are all a program needs. Start with [sprite.h](include/withbones/sprite.h).
- `src` is the library, with a folder for each part and its tests. Drawing with OpenGL is in `src/opengl.c`. Private headers are in `src/include`.
- `viewer` is `withbones`. It only uses the public headers.
- `editor` is `wbedit`. It only uses the public headers too. Its buttons and icons are sprites, drawn by [skin.c](editor/skin.c).
- `samples` has the sprites on this page, each with its image and a WebP of its animation, and a dinosaur with three skins in two sizes. One of the tests loads a sample image.
- `vendor` has other people's code, as submodules.

### Format and test

[STYLE.md](STYLE.md) says how the code should read. `make format` takes care of the spacing, and needs clang-format 23.

```sh
make test                 # Everything
make test TEST=animation  # Only the suites with "animation" in their file's name
```

Each C file in a `test` folder is a separate Unity suite. They cover the whole library, and load, save and animate a dinosaur. The texture and drawing tests use stand-ins for OpenGL's functions, so they need no window. How things look on a real graphics card is not tested.

`make clean` removes everything that was built.

## License

WithBones has the [MIT license](LICENSE). You can use it in anything, including closed and commercial programs, as long as you include its license text, such as on a page of credits. Include [yyjson's](https://github.com/ibireme/yyjson/blob/master/LICENSE) too, because it is part of the library.

stb is in the public domain, and Unity, which only the tests use, has the MIT license. The logo uses Titan One under the [SIL Open Font License](viewer/assets/TitanOne-OFL.txt), and the editor uses Fira Sans under [the same one](editor/assets/FiraSans-OFL.txt). The licenses for what is inside the web page are published with it, in [licenses.txt](https://ryanbalsdon.github.io/withbones/licenses.txt).
