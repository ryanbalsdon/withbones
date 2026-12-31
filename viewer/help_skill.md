---
name: withbones
description: Cut, lay out and animate 2D sprites for WithBones by writing their JSON file, and check them with the withbones command. Use when making or changing a WithBones sprite.
---

# Making a WithBones sprite

A sprite is one image (PNG or JPEG) cut into layers that move like a paper puppet. Its JSON
file says where each layer is in the image, where it goes, and how it moves. Each has a
bone that turns around a pivot, and carries its children with it.

Work in this order: draw, cut, lay out, animate. Look at a picture after each step, and fix
what is wrong before the next one.

## Commands

    withbones SPRITE.json --info
    withbones SPRITE.json --info --animation NAME --time SECONDS
    withbones SPRITE.json --save layout.png
    withbones SPRITE.json --animation NAME --time SECONDS --save pose.png
    withbones SPRITE.json --animation NAME --time 0,0.25,0.5 --save pose.png

- `--info` says what is wrong and where, or lists the animations, the tree of layers and the order they
  are drawn in, in the layout or at that time, with the alpha of those that are see-through.
- `--save` writes a PNG with a transparent background. It shows exactly the sprite's `frame`, with one pixel
  for each of the frame's, so every picture of a sprite has the same scale and place. `--size 1440` makes the
  longest side that long instead. Anything that moves outside the frame is cut off, and it says so.
  `--margin 0.5` shows more, with half of the frame's longest side added on each side. A person sees the frame
  without a margin too.
- Without a `frame`, pictures are square, 800 pixels wide, and go by the corners of the layers in the layout,
  with a margin of 0.35, or 0.15 for a person. So give every sprite a frame. Never add a layer to make room.
- Several times save numbered pictures, such as pose-1.png to pose-3.png, or pose-01.png to pose-12.png.
- Always use one of these. Without them it shows the sprite to a person, and waits for them. If they leave it
  open, it shows each change to the files as you save it.
- It ends with 0 if everything worked, 1 if a file has a problem and 2 if the command does.

To show a person your work, do not build a page or a tool for it. Open the sprite in the editor, where
they can play its animations and change anything:

    wbedit SPRITE.json

- It loads the image that the file names, and runs until they close it, so start it in the background.
- They can save over the file, so read it again before you change it.
- It needs a screen. Use `--save` for your own checks.

## Draw

- To keep a hand or foot on something that moves apart from the body, or stays still, make the
  forearm or calf a child of that thing. See "Joints that stretch".
- Split anything that something else passes through. A coat needs a back and a front with the legs
  between them, and a ring around an arm needs a far half and a near half.
- Draw what a moving part uncovers, such as the keys under a hand that lifts.
- Give each part a solid, rounded end that reaches under its neighbour at the joint, with no outline on
  the hidden end.
- Draw cloth, tails and other parts that bend as one shape, bent about halfway between their extremes,
  and cut it into strips afterwards.
- Leave eyes, mouths and anything else that changes off the face, and draw them as separate parts.
- Draw every part at the same scale, with 1 to 2 image pixels for each screen pixel. To show the sprite
  much smaller too, make a smaller copy of the whole image, and give it after the sprite:
  `withbones SPRITE.json SMALL.png --save pose.png`. The sprite's file stays the same.
- Use a transparent background, with empty space around each part.

## A complete example

This is for an image 200 pixels wide and 100 high. The body is at the left of the image. The arm
lies beside it, pointing right, with its shoulder at its left end.

```json
{
  "image": {"file": "puppet.png", "size": [200, 100], "frame": [160, 150]},
  "layers": [
    {"name": "body", "cut": [0, 0, 80, 100], "pivot": [40, 100], "translation": [10, 40], "children": [
      {"name": "arm", "cut": [100, 40, 180, 60], "pivot": [105, 50], "translation": [-45, -20],
       "rotation": -30}
    ]}
  ],
  "animations": [
    {"name": "wave", "length": 1, "looping": true, "layers": {
      "arm": [
        {"time": 0, "rotation": 0},
        {"time": 0.5, "rotation": 75},
        {"time": 1, "rotation": 0}
      ]
    }}
  ]
}
```

Places are pixels of the image, measured right and down from its upper left. So up is negative.
Rotations are degrees counterclockwise. Only the keys described below can be used. There are no
comments.

- `image`: the `file` to use if the command gives no other after the sprite, as a path from the
  sprite's folder, and its `size`. Places are pixels of an image this size. Another image with the same
  proportions can be used without changing anything here. Its `frame` is optional, see below.
- `scale`: the size of the whole sprite. Leave it out, because programs choose a size themselves.
- `layers`: the layers that have no parent. Most sprites have one, such as the body.
- `animations`: see below.

A layer needs a `name`. The rest is optional:

- `name`: up to 31 bytes long, and different from every other layer's.
- `z`: a whole number, 0 if it is missing. It is added to the parent's `z`, and layers are drawn from the
  lowest total to the highest. So -1 puts an arm and its hand behind the body, and 1 in front of it. Those
  with the same total are drawn in the order of the file.
- `hidden`: true to not draw this layer. Its children still show.
- `cut`, `shape`, `pivot`, `translation`, `rotation`, `alpha`, `follows`, `halfway`: see below.
- `children`: layers that move with this one. They have the same keys.

## Cut: where each layer is in the image

- `cut`: the left, top, right and bottom of the layer's box in the image.
- `shape`: the box to draw it at, if that is not the same. Use it to correct a part that was drawn
  at the wrong size or the wrong way round, or to join strips that are apart in the image.
  Cut those half a pixel inside the edges that join, or a faint line shows between them. Make that a
  whole pixel if there is a copy of the image at half the size.

Each can be four corners instead, in this order: lower left, lower right, upper left, upper right.
For example, `[[10, 90], [40, 95], [12, 20], [38, 22]]`. They do not have to make a rectangle.

A layer without a `cut` is only a bone. Use one to move several parts together when none of them is
the natural parent, such as hips that carry the torso and both legs. `--info` marks it with
"(no picture)".

- Measure each part's box in the image instead of guessing. Ignore nearly transparent pixels, since
  a few stray ones can make the box far too large, but leave room for soft edges.
- Include the whole part and nothing else. A layer shows everything inside its corners.
- Two layers can cut the same place, such as a window sill drawn again in front of a character.

## Lay out: put the layers together

- `pivot`: the joint the layer turns around, as a place in the image, or on its `shape` if it has one.
  Put it inside the overlap with its parent. It can also be outside the layer, such as at the middle of
  a ball that a spark circles.
- `translation`: how far to move the layer, right and down. It is not the place it ends up.
- `rotation`: how far to turn it around the pivot.
- `alpha`: from 0 for invisible to 1 for solid. Its children are the same, apart from those with an
  alpha of their own. Leave it out to use the parent's.

A child gets everything its parent does, so leave the parent's own movement out of these. A part
that is already in the right place beside its parent in the image needs no translation. For others:

    translation = where the pivot should be on the parent - the pivot

Both are places in the image. In the example the shoulder is at (60, 30) on the body, and the arm's
pivot is (105, 50), so the translation is (-45, -20).

If the parts were drawn in place and then moved apart to fill the image, use those moves instead:

    translation = the part's way back - its parent's way back

### The frame

The `frame` of the `image` is the width and height of the area that is meant to be seen, such as
`"frame": [160, 150]`. It decides the size of saved pictures, and the editor draws a line around it. It is in
the same pixels as everything else, and always starts at the upper left corner of the image, at (0, 0). So a
place is inside if it is from 0 to 160 across and from 0 to 150 down.

- It is about where the layers end up, not where they are cut. It can be smaller or larger than the image.
- It does not move anything. Put the whole sprite inside it with the `translation` of the layer that has all
  the others below it. In the example that moves the puppet 10 right and 40 down, so that there is room for
  the arm when it is up.
- Leave room for everything that the animations do, or save pictures of them and look for messages about
  layers that reach outside. Something can go outside on purpose, such as a character that walks away.

### Joints that stretch

Where one drawing was cut in two, such as a thigh and a calf, or strips of cloth, a gap opens when
it bends. Cut both as four corners that share the two where they meet, and have one layer's corners
follow the other's bone:

    {"name": "calf", "cut": [...], "follows": {"upper left": "thigh", "upper right": "thigh"}}

- `follows`: the layer that each corner moves with, instead of its own. That can be any other layer.
  Its own layer's translation and rotation no longer move the corner. It does not snap to the other
  layer, so to stay joined it has to be at the same place as that layer's corner, in the image or in
  their `shape`s.
- `halfway`: the same, but puts the corner between the two bones. To share the bend, make the calf's
  upper corners go halfway to the thigh, and the thigh's lower ones halfway to the calf. A strip
  between two others needs all four corners halfway, two to each neighbour.

The two pieces can have different parents. For an arm that holds a moving object, make the upper arm
a child of the torso and the forearm a child of the object, and join them at the elbow.

## Animate: animations and keyframes

Each animation is listed once, and says how it moves every layer. Layers that are not in it stay in
their layout.

- `name`: up to 31 bytes long, and different from the other animations'.
- `length`: in seconds.
- `looping`: true to start again at the end. Otherwise it holds the last pose.
- `layers`: the name of each layer that moves, with a list of its keyframes.

Write only the keyframes where a movement changes, and let the easing do the rest, so that a person can
edit them.

A keyframe has a `time` in seconds, from 0 to the length, and at least one of these. They have the
same names as in the layout and are added to it, so an arm at rest has a rotation of 0 even if its
layout turns it by 30:

- `translation`: right and down, along the parent's axes.
- `rotation`: in degrees counterclockwise.
- `pivot`: how far to move the pivot, right and down. It helps when a thing turns around one place
  and then another, such as a box that tips from corner to corner.
- `scale`: across and up, around the pivot. These multiply, so 1 is no change.
- `alpha`: from 0 to 1. This one is not added. It replaces the layout's alpha while the animation plays,
  for the layer and for children without their own.
- `z`: a whole number, added to the layout's. Its children come with it. Layers swap when their totals
  cross, so going from 1 to -1 swaps them halfway. To choose the moment, use the easing `"hold"`.
- `easing`: how each kind of movement in the keyframe goes on to the next one of its kind. To ease two
  kinds differently, such as a `z` that holds while a translation moves on, write two keyframes with the
  same time.
  - `"ease_in_out_sine"`, the default, starts and stops slowly.
  - `"ease_in_sine"` starts slowly and is fastest at the end.
  - `"ease_out_sine"` starts fast and stops slowly.
  - `"linear"` keeps one speed. Use it when a thing keeps moving through several keyframes.
  - `"hold"` stays as it is, and jumps when the next keyframe comes.

Each kind of movement goes from one keyframe that has it to the next one that does. A keyframe that
leaves one out says nothing about it, and does not put it back to 0. Until its first keyframe a layer is
as it is in the layout, and then it jumps there, so start at time 0 unless you want that. After the last
keyframe it stays there. Turning from 350 to 10 goes the long way back: write -10 to 10.

- For a loop, give each kind of movement the same values at time 0 and at the length.
- For something that only appears sometimes, such as a flash or a second mouth, give it an alpha of 0
  in its layout, and end its keyframes with an alpha of 0. Give it its starting size and place before
  it shows. To repeat it, move it back to its start while it is invisible.
- To swap two drawings at once, change both alphas in keyframes at the same time, and give every one of
  them the easing `"hold"`. That also works for any other sudden change.
- Overlapping layers show through each other while they are half faded, so fade a whole character
  quickly.
- To move the whole sprite, such as for a jump, animate the layer that has all the others below it.

## Check your work

- Run `--info`, and check that the tree of layers is what you meant.
- Check that `--info` gives the frame you meant, and that nothing is cut off by accident in any animation.
- In the layout, check that every layer is whole, in its place, and in front of the right ones.
- Save poses at the keyframes and between them, at each joint's widest turn, and just before and after a
  swap. Look for gaps, seams, strips that fold over themselves and parts that turn the wrong way.
- Look at the pictures over a bright colour, because dark hides gaps.
- For a loop, compare a time just before the end with time 0. The length itself shows time 0 again.
  Look just after the start too, and where hidden parts reappear.
