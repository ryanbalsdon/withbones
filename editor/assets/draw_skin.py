"""Draws skin.png, the sheet that the editor's own sprites are cut from.

Everything is white or grey, because the editor tints it. Run this again after changing
it: python3 editor/assets/draw_skin.py (needs Pillow).

The sheet is 512 pixels square and drawn at twice the size it is shown. skin.c knows where
everything is: plates are 64 pixels, in the top row, and icons are 48 pixels, in rows of
ten below them, in the order of the icon_t list.
"""
import math
import os
from PIL import Image, ImageDraw, ImageFilter

SIZE = 512
FINE = 8  # everything is drawn this many times larger and then shrunk, to smooth it
sheet = Image.new("RGBA", (SIZE, SIZE), (255, 255, 255, 0))


def shape(size, draw):
    """Returns a mask of what draw() draws in white, in the sheet's pixels."""
    mask = Image.new("L", (size * FINE, size * FINE), 0)
    draw(Pen(ImageDraw.Draw(mask)))
    return mask.resize((size, size), Image.LANCZOS)


class Pen:
    """Draws in the sheet's pixels, with round ends on every line."""

    def __init__(self, target):
        self.target = target

    def dot(self, x, y, radius, fill=255):
        self.target.ellipse([(x - radius) * FINE, (y - radius) * FINE, (x + radius) * FINE, (y + radius) * FINE], fill=fill)

    def line(self, *points, width=4, fill=255):
        for (ax, ay), (bx, by) in zip(points, points[1:]):
            length = math.hypot(bx - ax, by - ay)
            nx, ny = -(by - ay) / length * width / 2, (bx - ax) / length * width / 2
            self.area((ax + nx, ay + ny), (bx + nx, by + ny), (bx - nx, by - ny), (ax - nx, ay - ny), fill=fill)
        for x, y in points:
            self.dot(x, y, width / 2, fill)

    def area(self, *points, fill=255):
        self.target.polygon([(x * FINE, y * FINE) for x, y in points], fill=fill)

    def box(self, left, top, right, bottom, radius=0, fill=255):
        self.target.rounded_rectangle([left * FINE, top * FINE, right * FINE - 1, bottom * FINE - 1], radius * FINE, fill=fill)

    def frame(self, left, top, right, bottom, radius, width=4):
        self.box(left, top, right, bottom, radius)
        self.box(left + width, top + width, right - width, bottom - width, max(radius - width, 0), fill=0)

    def arc(self, x, y, radius, start, end, width=4):
        """Clockwise from start to end, in degrees from three o'clock."""
        steps = max(int(abs(end - start) / 3), 2)
        turn = [math.radians(start + (end - start) * i / steps) for i in range(steps + 1)]
        self.line(*[(x + radius * math.cos(a), y + radius * math.sin(a)) for a in turn], width=width)


def paste(mask, x, y, grey=None):
    grey = grey or Image.new("L", mask.size, 255)
    sheet.paste(Image.merge("RGBA", (grey, grey, grey, mask)), (x, y))


# ---- Plates. The middle 16 pixels of each stretch, and the corners keep their shape ----

def gradient(top, bottom, size=64):
    image = Image.new("L", (1, size))
    for y in range(size):
        image.putpixel((0, y), int(top + (bottom - top) * y / (size - 1)))
    return image.resize((size, size))


def raised():
    """A button. Lit from above, with a darker lip at the bottom."""
    outside = shape(64, lambda pen: pen.box(2, 2, 62, 62, 16))
    face = shape(64, lambda pen: pen.box(2, 2, 62, 57, 16))
    grey = Image.composite(gradient(255, 232), Image.new("L", (64, 64), 150), face)
    shine = shape(64, lambda pen: (pen.box(2, 2, 62, 57, 16), pen.box(2, 5, 62, 60, 16, fill=0)))
    paste(outside, 0, 0, Image.composite(Image.new("L", (64, 64), 255), grey.point(lambda v: int(v * 0.94)), shine))


def flat():
    paste(shape(64, lambda pen: pen.box(2, 2, 62, 62, 16)), 64, 0)


def inset():
    """A field to type in, with a shadow along the top."""
    outside = shape(64, lambda pen: pen.box(2, 2, 62, 62, 14))
    inside = shape(64, lambda pen: pen.box(4, 7, 60, 61, 12)).filter(ImageFilter.GaussianBlur(1.5))
    paste(outside, 128, 0, Image.composite(Image.new("L", (64, 64), 255), Image.new("L", (64, 64), 165), inside))


def ring():
    paste(shape(64, lambda pen: pen.frame(2, 2, 62, 62, 16, 4)), 192, 0)


def shadow():
    paste(shape(64, lambda pen: pen.box(12, 12, 52, 52, 12)).filter(ImageFilter.GaussianBlur(5)), 256, 0)


def pill():
    paste(shape(64, lambda pen: pen.box(2, 14, 62, 50, 18)), 320, 0)


def knob():
    outside = shape(64, lambda pen: pen.dot(32, 32, 15))
    inside = shape(64, lambda pen: pen.dot(32, 32, 11))
    paste(outside, 384, 0, Image.composite(Image.new("L", (64, 64), 255), Image.new("L", (64, 64), 40), inside))


def line():
    """A strip that is solid along the middle and fades at both edges, for smooth lines."""
    mask = Image.new("L", (64, 64), 0)
    for y in range(20, 44):
        for x in range(4, 64):
            mask.putpixel((x, y), 255 if 22 <= y < 42 else 90)
    paste(mask, 448, 0)


# ---- Icons. Each is 48 pixels square ----

def plus(pen):
    pen.line((24, 11), (24, 37), width=5)
    pen.line((11, 24), (37, 24), width=5)


def folder(pen):
    pen.area((7, 14), (10, 11), (19, 11), (23, 16), (38, 16), (41, 19), (41, 36), (38, 39), (10, 39), (7, 36))
    pen.line((12, 23), (36, 23), width=3, fill=0)


def disk(pen):
    pen.area((9, 12), (12, 9), (33, 9), (39, 15), (39, 36), (36, 39), (12, 39), (9, 36))
    pen.box(16, 9, 30, 18, 1, fill=0)
    pen.box(24, 11, 27, 16, 0)
    pen.dot(24, 29, 5.5, fill=0)


def undo(pen):
    pen.arc(26, 27, 11, -160, 90, width=5)
    pen.line((26, 38), (17, 38), width=5)
    pen.area((7, 21), (21, 12), (21, 30))


def redo(pen):
    pen.arc(22, 27, 11, -20, -270, width=5)
    pen.line((22, 38), (31, 38), width=5)
    pen.area((41, 21), (27, 12), (27, 30))


def eye(pen):
    outline = [(6 + 36 * t / 20, 24 - 12 * math.sin(math.pi * t / 20)) for t in range(21)]
    outline += [(42 - 36 * t / 20, 24 + 12 * math.sin(math.pi * t / 20)) for t in range(21)]
    pen.area(*outline)
    pen.dot(24, 24, 8, fill=0)
    pen.dot(24, 24, 4.5)


def eye_shut(pen):
    curve = [(7 + 34 * t / 20, 22 + 10 * math.sin(math.pi * t / 20)) for t in range(21)]
    pen.line(*curve, width=4)
    for x, y, dx, dy in ((12, 28, -4, 5), (20, 32, -2, 6), (28, 32, 2, 6), (36, 28, 4, 5)):
        pen.line((x, y), (x + dx, y + dy), width=4)


def bin_(pen):
    pen.box(10, 12, 38, 16, 2)
    pen.box(19, 8, 29, 14, 2)
    pen.area((13, 19), (35, 19), (33, 40), (15, 40))
    for x in (20, 24, 28):
        pen.line((x, 23), (x, 36), width=2, fill=0)


def move(pen):
    pen.line((24, 12), (24, 36), width=4)
    pen.line((12, 24), (36, 24), width=4)
    for ax, ay in ((0, -1), (0, 1), (-1, 0), (1, 0)):
        x, y = 24 + 18 * ax, 24 + 18 * ay
        pen.area((x, y), (x - 7 * ax + 6 * ay, y - 7 * ay + 6 * ax), (x - 7 * ax - 6 * ay, y - 7 * ay - 6 * ax))


def rotate(pen):
    pen.arc(24, 25, 13, -50, 230, width=5)
    pen.area((24, 4), (24, 20), (37, 12))


def scale(pen):
    pen.box(8, 24, 24, 40, 2)
    pen.line((25, 23), (37, 11), width=5)
    pen.area((41, 7), (41, 21), (27, 7))


def pivot(pen):
    pen.dot(24, 24, 13)
    pen.dot(24, 24, 9, fill=0)
    pen.dot(24, 24, 3.5)
    for ax, ay in ((0, -1), (0, 1), (-1, 0), (1, 0)):
        pen.line((24 + 12 * ax, 24 + 12 * ay), (24 + 18 * ax, 24 + 18 * ay), width=4)


def play(pen):
    pen.area((15, 9), (15, 39), (39, 24))


def pause(pen):
    pen.box(13, 10, 21, 38, 2)
    pen.box(27, 10, 35, 38, 2)


def to_start(pen):
    pen.box(11, 11, 16, 37, 1)
    pen.area((37, 11), (37, 37), (18, 24))


def to_end(pen):
    pen.box(32, 11, 37, 37, 1)
    pen.area((11, 11), (11, 37), (30, 24))


def previous(pen):
    pen.line((21, 13), (10, 24), (21, 35), width=5)
    pen.area((33, 15), (42, 24), (33, 33), (24, 24))


def next_(pen):
    pen.line((27, 13), (38, 24), (27, 35), width=5)
    pen.area((15, 15), (24, 24), (15, 33), (6, 24))


def loop(pen):
    pen.line((12, 27), (12, 17), (32, 17), width=4)
    pen.line((36, 21), (36, 31), (16, 31), width=4)
    pen.area((40, 17), (30, 9), (30, 25))
    pen.area((8, 31), (18, 23), (18, 39))


def scissors(pen):
    pen.line((16, 15), (39, 35), width=4)
    pen.line((16, 33), (39, 13), width=4)
    for y in (13, 35):
        pen.dot(13, y, 7)
        pen.dot(13, y, 3.2, fill=0)


def figure(pen):
    """A paper puppet, for laying out."""
    pen.dot(24, 11, 6)
    pen.line((24, 19), (24, 30), width=8)
    pen.line((22, 21), (11, 27), width=4)
    pen.line((26, 21), (37, 27), width=4)
    pen.line((23, 31), (17, 41), width=5)
    pen.line((25, 31), (31, 41), width=5)


def film(pen):
    pen.box(7, 11, 41, 37, 4)
    for x in (11, 18.5, 26, 33.5):
        pen.box(x, 13.5, x + 4, 17, 1, fill=0)
        pen.box(x, 31, x + 4, 34.5, 1, fill=0)
    pen.area((20, 20), (20, 28.5), (28, 24.2), fill=0)


def chevron(pen):
    pen.line((19, 14), (29, 24), (19, 34), width=5)


def check(pen):
    pen.line((11, 25), (20, 34), (37, 14), width=6)


def cross(pen):
    pen.line((13, 13), (35, 35), width=5)
    pen.line((35, 13), (13, 35), width=5)


def link(pen):
    pen.frame(6, 17, 27, 31, 7, 4)
    pen.frame(21, 17, 42, 31, 7, 4)
    pen.box(16, 22, 32, 26, 2)


def copy(pen):
    pen.frame(9, 8, 29, 32, 4, 4)
    pen.box(18, 15, 40, 41, 4, fill=0)
    pen.box(20, 17, 38, 39, 3)


def magnet(pen):
    pen.line((13, 11), (13, 24), width=8)
    pen.line((35, 11), (35, 24), width=8)
    pen.arc(24, 25, 11, 180, 0, width=8)
    pen.box(7, 14, 19, 17, 0, fill=0)
    pen.box(29, 14, 41, 17, 0, fill=0)


def ghosts(pen):
    """Three poses, one behind the other, for the onion skin."""
    for x, fill in ((15, 90), (22, 150)):
        pen.dot(x, 24, 13, fill)
    pen.dot(30, 24, 14, 0)
    pen.dot(31, 24, 12)


def picture(pen):
    pen.frame(7, 10, 41, 38, 4, 4)
    pen.dot(17, 19, 3.5)
    pen.area((12, 34), (21, 25), (26, 29), (32, 21), (37, 27), (37, 34))


def fit(pen):
    for x, y, dx, dy in ((9, 9, 1, 1), (39, 9, -1, 1), (9, 39, 1, -1), (39, 39, -1, -1)):
        pen.line((x + 9 * dx, y), (x, y), (x, y + 9 * dy), width=4)
    pen.box(18, 18, 30, 30, 2)


def more(pen):
    for x in (12, 24, 36):
        pen.dot(x, 24, 4)


def help_(pen):
    pen.arc(24, 18, 8, 180, 400, width=5)
    pen.line((29.5, 24), (24, 29), (24, 31), width=5)
    pen.dot(24, 39, 3.2)


def forward(pen):
    pen.box(18, 18, 40, 40, 3)
    pen.frame(8, 8, 30, 30, 3, 3)
    pen.box(16, 16, 40, 40, 3, fill=0)
    pen.box(18, 18, 40, 40, 3)


def backward(pen):
    pen.frame(18, 18, 40, 40, 3, 3)
    pen.box(6, 6, 32, 32, 3, fill=0)
    pen.box(8, 8, 30, 30, 3)


# Keyframes each have a shape of their own, with a dark edge to stand out from the timeline.
def marker(points=None, radius=None):
    def draw(pen, size=0, fill=255):
        if radius:
            pen.dot(24, 24, radius + size, fill)
        else:
            pen.area(*[(24 + x * (1 + size / 11), 24 + y * (1 + size / 11)) for x, y in points], fill=fill)
    return draw


diamond = marker([(0, -13), (13, 0), (0, 13), (-13, 0)])
circle = marker(radius=10)
triangle = marker([(0, -12), (12, 10), (-12, 10)])
square = marker([(-10, -10), (10, -10), (10, 10), (-10, 10)])
cross_marker = marker([(-4, -12), (4, -12), (4, -4), (12, -4), (12, 4), (4, 4), (4, 12), (-4, 12), (-4, 4), (-12, 4),
                       (-12, -4), (-4, -4)])
drop = marker([(0, -14), (9, 1), (8, 7), (4, 11), (0, 12), (-4, 11), (-8, 7), (-9, 1)])


def flag(pen):
    """The top of the line that shows the current time."""
    pen.area((14, 10), (34, 10), (34, 24), (24, 36), (14, 24))


def bone(pen):
    pen.line((15, 33), (33, 15), width=7)
    for x, y in ((10, 32), (16, 38), (32, 10), (38, 16)):
        pen.dot(x, y, 5.5)


icons = [plus, folder, disk, undo, redo, eye, eye_shut, bin_, move, rotate,
         scale, pivot, play, pause, to_start, to_end, previous, next_, loop, scissors,
         figure, film, chevron, check, cross, link, copy, magnet, ghosts, picture,
         fit, more, help_, forward, backward, flag, bone]
markers = [diamond, circle, triangle, square, drop, cross_marker]

for draw in (raised, flat, inset, ring, shadow, pill, knob, line):
    draw()
for i, icon in enumerate(icons):
    paste(shape(48, icon), i % 10 * 48, 64 + i // 10 * 48)
for i, draw in enumerate(markers):
    outside = shape(48, lambda pen: draw(pen, 3))
    inside = shape(48, lambda pen: draw(pen))
    place = len(icons) + i
    white, dark = Image.new("L", (48, 48), 255), Image.new("L", (48, 48), 30)
    paste(outside, place % 10 * 48, 64 + place // 10 * 48, Image.composite(white, dark, inside))

sheet.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "skin.png"))
