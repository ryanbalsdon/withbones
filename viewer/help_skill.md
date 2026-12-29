---
name: withbones
description: Cut, lay out and animate 2D sprites for WithBones by writing their JSON file, and check them with the withbones command. Use when making or changing a WithBones sprite.
---

# Making a WithBones sprite

A sprite is one image (PNG or JPEG) cut into pieces that move like a paper puppet. Its JSON
file says where each piece is in the image, where it goes, and how it moves. The pieces are
called layers. Each has a bone that turns around a pivot, and carries its children with it.

Work in this order: plan, draw, cut, lay out, animate. Look at a picture after each step, and fix
what is wrong before the next one.

## Commands

    withbones SPRITE.json --info
    withbones SPRITE.json IMAGE --save layout.png
    withbones SPRITE.json IMAGE --animation NAME --time SECONDS --save pose.png
    withbones SPRITE.json IMAGE --animation NAME --time 0,0.25,0.5 --save pose.png

- `--info` says what is wrong and where, or lists the animations and the tree of layers.
- `--save` writes a PNG 800 pixels wide and high, with a transparent background. Every picture of a
  sprite has the same scale, which fits its layout and all of its animations. A part that is scaled
  to 0 still takes up room there, so keep it near where it appears.
- Several times save numbered pictures: pose-1.png, pose-2.png and pose-3.png. With 10 or more the
  numbers start at 01, and with 100 or more at 001.
- Always use one of these. Without them it opens a window and waits for a person to close it.
- It ends with 0 if everything worked, 1 if a file has a problem and 2 if the command does.

## Plan

Start from the size the sprite will have on the screen, because it decides what is worth moving:

    pixels per unit = sprite's height on the screen / sprite's height in y
    how far a bone's end moves = its length in x and y * pixels per unit * degrees / 57

- Sketch the most extreme pose first. It shows what gets uncovered, what has to stretch, and which
  points must stay together, such as a wrist and a cuff.
- Do not make a bone whose end moves less than about 2 pixels. A finger 4 pixels long that turns
  15 degrees moves 1, and nobody will see it. Turn it further, or leave it in its parent's piece.
- Prefer a few long bones that move clearly, such as a scarf or a sword, to many small ones.
- Keep things that always move together in one piece, such as a hand and the sword it holds.
- To keep a hand or foot on something that moves apart from the body, or stays still, make the
  forearm or calf a child of that thing. See "Joints that stretch".
- Split anything that something else passes through. A coat needs a back and a front with the legs
  between them, and a ring around an arm needs a far half and a near half.

## Draw

- Draw the whole sprite put together first, then draw its parts to match.
- Draw what a moving part uncovers, such as the keys under a hand that lifts.
- Give each part a rounded end that reaches under its neighbour at the joint, with no outline on the
  hidden end. A cuff or sleeve hides a joint best.
- Draw cloth, tails and other parts that bend as one shape, and cut it into strips afterwards.
- Leave eyes, mouths and anything else that changes off the face, and draw them as separate parts.
- Draw every part at the same scale. Aim for 1 to 2 image pixels for each screen pixel, which is
  image width / pixels per unit. Fewer looks blurred, and many more makes thin lines flicker.
- Use a transparent background, with empty space around each part.

## A complete example

This is for an image 200 pixels wide and 100 high. The body is at the left of the image. The arm
lies beside it, pointing right, with its shoulder at its left end.

```json
{
  "scale": 1,
  "layers": [
    {
      "name": "body",
      "render_order": 0,
      "vertices": [
        {"x": 0.0, "y": 0.0, "u": 0.0, "v": 0.0},
        {"x": 0.4, "y": 0.0, "u": 0.4, "v": 0.0},
        {"x": 0.0, "y": 0.5, "u": 0.0, "v": 1.0},
        {"x": 0.4, "y": 0.5, "u": 0.4, "v": 1.0}
      ],
      "layout": {"pivot": {"x": 0.2, "y": 0.0}, "position": {"x": 0, "y": 0}, "rotation": 0},
      "children": [
        {
          "name": "arm",
          "render_order": 1,
          "vertices": [
            {"x": 0.5, "y": 0.2, "u": 0.5, "v": 0.4},
            {"x": 0.9, "y": 0.2, "u": 0.9, "v": 0.4},
            {"x": 0.5, "y": 0.3, "u": 0.5, "v": 0.6},
            {"x": 0.9, "y": 0.3, "u": 0.9, "v": 0.6}
          ],
          "layout": {
            "pivot": {"x": 0.525, "y": 0.25},
            "position": {"x": -0.225, "y": 0.1},
            "rotation": -30
          },
          "animations": [
            {
              "name": "wave",
              "length": 1,
              "doLoop": 1,
              "keyframes": [
                {"type": 1, "time": 0.0, "z": 0, "easeIn": 1, "easeOut": 1},
                {"type": 1, "time": 0.5, "z": 75, "easeIn": 1, "easeOut": 1},
                {"type": 1, "time": 1.0, "z": 0, "easeIn": 1, "easeOut": 1}
              ]
            }
          ]
        }
      ]
    }
  ]
}
```

Only the keys described below can be used. `scale`, `layers`, `name`, `u` and `v` are required.
Other missing numbers count as 0. There are no comments.

- `scale`: the size of the whole sprite. Use 1, because programs choose a size themselves.
- `layers`: the layers that have no parent. Most sprites have one, such as the body.

A layer has:

- `name`: up to 31 bytes long, and different from every other layer's.
- `render_order`: a whole number. Lower ones are behind. This has nothing to do with parents, so an
  arm can be behind its own body.
- `hidden`: 1 to not draw this layer. Its children still show.
- `vertices`, `layout`, `animations`: see below.
- `children`: layers that move with this one. They have the same keys.

## Cut: vertices

List four corners in this order: lower left, lower right, upper left, upper right. They do not
have to make a rectangle.

A layer without `vertices` is only a bone. Use one to move several parts together when none of them
is the natural parent, such as hips that carry the torso and both legs. `--info` marks it with
"(no picture)".

- `u`, `v`: the corner's place in the image, from (0, 0) at its lower left to (1, 1).
- `x`, `y`: the corner's place in the layer's shape. Y points up.

Work both out from pixels, where px and py are measured from the image's upper left. Both x and y
are divided by the width, to keep the picture's proportions:

    u = px / width     v = 1 - py / height
    x = px / width     y = (height - py) / width

- Use these for every layer, so that they all measure in one way. If a part was drawn at the wrong
  size, multiply its x and y distances from the pivot, and leave u and v alone.
- Measure each part's box in the image instead of guessing. Ignore nearly transparent pixels, since
  a few stray ones can make the box far too large, but leave room for soft edges.
- Include the whole part and nothing else. A piece shows everything inside its corners.

## Lay out: put the pieces together

- `pivot`: the joint the layer turns around, in the same x and y as its vertices. Put it inside the
  overlap with its parent.
- `position`: how far to move the layer from where its shape is. It is not the place it ends up.
- `rotation`: degrees counterclockwise, around the pivot.

A child gets everything its parent does, so leave the parent's own movement out of these. A part
that is already in the right place beside its parent in the image has position 0, 0. For others:

    position = where the pivot should be on the parent - the pivot

Both are places in the image, in x and y. In the example the shoulder is at (0.3, 0.35) on the
body, and the arm's pivot is (0.525, 0.25), so the position is (-0.225, 0.1).

If the parts were drawn in place and then moved apart to fill the image, use those moves instead.
Work out how far each part has to go to get back, in x and y:

    position = the part's way back - its parent's way back

### Joints that stretch

Where one drawing was cut in two, such as a thigh and a calf, or strips of cloth, a gap opens when
it bends. Give both pieces the same x, y, u and v at the two corners where they meet, and have one
piece's corners follow the other's bone:

    {"x": 0.53, "y": 0.13, "u": 0.53, "v": 0.13, "follows": "thigh"}

- `follows`: the name of any other layer. The corner then moves with that layer's bone and not its
  own, so copy x and y from the matching corner of that layer. Its own layout no longer applies.
- `halfway`: 1 to put the corner between the two bones. To share the bend, make the calf's upper
  corners follow the thigh halfway, and the thigh's lower ones follow the calf halfway.

The two pieces can have different parents. For an arm that holds a moving object, make the upper arm
a child of the torso and the forearm a child of the object, and join them at the elbow.

## Animate: animations and keyframes

An animation moves one layer. To move several, give each its own animation with the same name,
length and doLoop. They play together. Layers without one stay in their layout.

- `name`: up to 31 bytes long. Different from this layer's other animations.
- `length`: in seconds.
- `doLoop`: 1 to start again at the end, or 0 to hold the last pose.
- `keyframes`: the layer's changes from its layout, in any order.

Each keyframe has one kind of movement. To turn and move at once, use two.

- `time`: in seconds, from 0 to the length.
- `type`:
  - 0: move by x and y, along the parent's axes. 0.1 is a tenth of the image's width.
  - 1: turn by z degrees counterclockwise.
  - 2: move the pivot by x and y. This is rarely needed.
  - 3: scale by x and y around the pivot, where 1 is no change. Always give both.
- `easeIn`, `easeOut`: 1 to slow down on the way to this keyframe, or to start slowly from it.

These are added to the layout, so an arm at rest has z = 0 even if its layout turns it by 30.
Between two keyframes of one type the value goes evenly from one to the other. So turning from 350
to 10 goes the long way back: write -10 to 10. Before the first and after the last, it holds.

- For a loop, give each type the same values at time 0 and at the length.
- To swap drawings, such as two mouths, scale one to 0 and the other to 1, with two keyframes 0.001
  seconds apart. Do it in every animation. The plain layout still shows both.
- To move the whole sprite, such as for a jump, animate the layer that has all the others below it.

## Check your work

- Run `--info`, and check that the tree of layers is what you meant.
- In the layout, check that every piece is whole, in its place, and in front of the right ones.
- Save a pose at each different keyframe time and also between them, where fast movements and wide
  bends go wrong. Look for gaps, seams, and parts that turn the wrong way or around the wrong place.
- Look at every joint at its widest turn. A pivot in the wrong place may not show in the layout.
- For a loop, compare a time just before the end with time 0. The length itself shows time 0 again.
- Shrink the pictures to the real size, because `--save` usually enlarges the sprite. If two poses
  look the same there, the movement is too small.
