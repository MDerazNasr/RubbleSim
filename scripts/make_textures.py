#!/usr/bin/env python3
"""Draws RubbleSim's pixel-art textures (P7.3) into assets/.

Usage: python3 scripts/make_textures.py [output folder, default assets/]

Everything except the room's furniture pictures is drawn here, in code, in
the style of the learner's sprites (see docs/design/asset-review.md): small
pixel sizes, dark outlines, flat colours with one or two shades. The
furniture pictures are cut from the 2D!PIXX indoor tileset kept in
assets/third_party/2dpixx/ (CC BY 4.0, see assets/CREDITS.md).

Each texture follows its shape's layout (rendering/PrimitiveFactory.h):

- box:      96 x 64, a 3 x 2 grid of 32 x 32 faces:
            front, right, back / left, top, bottom
- cylinder: 64 x 64, the side wrapped across the top half (64 x 32), the
            top cap in the bottom-left 32 x 32, the bottom cap bottom-right
- sphere:   128 x 64, a world map (longitude across, latitude down)
- tile:     any size, repeats seamlessly (floor, wall)

Running it twice gives identical files (no randomness without a seed).
The list of what it made, with each texture's layout, is written to
assets/manifest.json; tests/check_assets.py checks the files against it.
"""

import json
import math
import pathlib
import random
import sys

import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
# Where to write: assets/ unless another folder is given (the tests make a
# second copy and compare it with the committed one).
ASSETS = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "assets"
TILESET = ROOT / "assets/third_party/2dpixx/2dpixx_ccart_indoor_tiles.png"
F = 32  # box face size in pixels
manifest = {}


def save(name, image, layout):
    path = ASSETS / name
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path)
    manifest[name] = layout


def rgba(c, a=255):
    return (c[0], c[1], c[2], a)


# ---------------------------------------------------------------- drawing --

class Canvas:
    """A small RGBA picture with pixel-art drawing helpers."""

    def __init__(self, w, h, fill=(0, 0, 0)):
        self.img = Image.new("RGBA", (w, h), rgba(fill))
        self.px = self.img.load()
        self.w, self.h = w, h

    def set(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[x, y] = rgba(c)

    def rect(self, x0, y0, x1, y1, c):  # inclusive corners
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.set(x, y, c)

    def outline(self, x0, y0, x1, y1, c):
        for x in range(x0, x1 + 1):
            self.set(x, y0, c)
            self.set(x, y1, c)
        for y in range(y0, y1 + 1):
            self.set(x0, y, c)
            self.set(x1, y, c)

    def paste(self, other, x, y):
        self.img.paste(other.img, (x, y))
        self.px = self.img.load()


def box_atlas(faces):
    """faces: dict name -> Canvas 32x32, names front right back left top bottom."""
    atlas = Canvas(3 * F, 2 * F)
    order = [["front", "right", "back"], ["left", "top", "bottom"]]
    for row, names in enumerate(order):
        for col, name in enumerate(names):
            atlas.paste(faces[name], col * F, row * F)
    return atlas.img


# ------------------------------------------------------------------ wood --

WOOD = {"out": (58, 36, 28), "dark": (96, 56, 34), "mid": (128, 74, 44),
        "light": (160, 98, 56), "hi": (190, 126, 72)}


def planks(c, x0, y0, x1, y1, horizontal=True, width=5, rng=None):
    """Fills a rectangle with planks: alternating shades, dark gaps, grain."""
    rng = rng or random.Random(1)
    shades = [WOOD["mid"], WOOD["light"]]
    length = (y1 - y0 + 1) if horizontal else (x1 - x0 + 1)
    for i in range(0, length, width):
        shade = shades[(i // width) % 2]
        for j in range(width):
            k = i + j
            if k >= length:
                break
            colour = WOOD["dark"] if j == width - 1 else shade
            if horizontal:
                for x in range(x0, x1 + 1):
                    grain = colour
                    if j not in (width - 1,) and rng.random() < 0.06:
                        grain = WOOD["dark"] if shade == WOOD["mid"] else WOOD["mid"]
                    c.set(x, y0 + k, grain)
            else:
                for y in range(y0, y1 + 1):
                    grain = colour
                    if j not in (width - 1,) and rng.random() < 0.06:
                        grain = WOOD["dark"] if shade == WOOD["mid"] else WOOD["mid"]
                    c.set(x0 + k, y, grain)


def crate_face(seed, top=False):
    c = Canvas(F, F, WOOD["mid"])
    planks(c, 0, 0, F - 1, F - 1, horizontal=not top, rng=random.Random(seed))
    # Frame: a lighter board round the edge, outlined.
    for t in range(1, 4):
        c.outline(t, t, F - 1 - t, F - 1 - t, WOOD["hi"] if t == 2 else WOOD["light"])
    c.outline(0, 0, F - 1, F - 1, WOOD["out"])
    c.outline(4, 4, F - 5, F - 5, WOOD["dark"])
    if not top:  # a diagonal brace
        for i in range(5, F - 5):
            for d in (-1, 0, 1):
                c.set(i, F - 1 - i + d, WOOD["light"] if d else WOOD["hi"])
            c.set(i, F - 1 - i - 2, WOOD["dark"])
    for x, y in ((2, 2), (F - 3, 2), (2, F - 3), (F - 3, F - 3)):
        c.set(x, y, (40, 40, 44))  # nails
    return c


def make_crate():
    faces = {n: crate_face(i, top=n in ("top", "bottom"))
             for i, n in enumerate(["front", "right", "back", "left", "top", "bottom"])}
    save("objects/crate.png", box_atlas(faces), "box")


def drawer_face(front):
    c = Canvas(F, F, WOOD["mid"])
    c.rect(1, 1, F - 2, F - 2, WOOD["mid"])
    c.outline(0, 0, F - 1, F - 1, WOOD["out"])
    if front:
        for y0 in (3, 17):
            c.rect(3, y0, F - 4, y0 + 11, WOOD["light"])
            c.outline(3, y0, F - 4, y0 + 11, WOOD["out"])
            c.rect(4, y0 + 1, F - 5, y0 + 1, WOOD["hi"])
            c.rect(12, y0 + 5, 19, y0 + 6, (150, 150, 160))  # handle
            c.rect(12, y0 + 7, 19, y0 + 7, (70, 70, 80))
    else:
        c.outline(3, 3, F - 4, F - 4, WOOD["dark"])
        c.rect(4, 4, F - 5, 4, WOOD["light"])
    return c


def make_drawer_box():
    faces = {n: drawer_face(n == "front") for n in
             ["front", "right", "back", "left", "bottom"]}
    top = Canvas(F, F)
    planks(top, 0, 0, F - 1, F - 1, horizontal=True, rng=random.Random(7))
    top.outline(0, 0, F - 1, F - 1, WOOD["out"])
    faces["top"] = top
    save("objects/drawer_box.png", box_atlas(faces), "box")


def bench_face(kind):
    c = Canvas(F, F, (40, 26, 20))
    if kind == "top":
        planks(c, 0, 0, F - 1, F - 1, horizontal=True, width=8,
               rng=random.Random(3))
    elif kind in ("front", "back"):
        planks(c, 0, 0, F - 1, 11, horizontal=True, width=6, rng=random.Random(4))
        c.rect(0, 12, F - 1, 12, WOOD["out"])
        for x0 in (1, F - 6):  # legs at the ends (the face is stretched 4:1)
            c.rect(x0, 13, x0 + 4, F - 1, WOOD["mid"])
            c.rect(x0, 13, x0, F - 1, WOOD["light"])
            c.outline(x0, 13, x0 + 4, F - 1, WOOD["out"])
    elif kind in ("left", "right"):
        planks(c, 0, 0, F - 1, 11, horizontal=True, width=6, rng=random.Random(5))
        c.rect(0, 12, F - 1, 12, WOOD["out"])
        c.rect(4, 13, F - 5, F - 1, WOOD["mid"])
        c.outline(4, 13, F - 5, F - 1, WOOD["out"])
    else:
        c.rect(0, 0, F - 1, F - 1, (40, 26, 20))
    c.outline(0, 0, F - 1, F - 1, WOOD["out"])
    return c


def make_bench():
    faces = {n: bench_face(n) for n in ["front", "right", "back", "left", "top", "bottom"]}
    save("objects/bench.png", box_atlas(faces), "box")


def toy_face(face):
    """Grey so the object's colour tints it: body 230, side 190, features black."""
    body = 235 if face != "side" else 200
    c = Canvas(F, F, (body, body, body))
    c.outline(0, 0, F - 1, F - 1, (16, 16, 16))
    c.outline(1, 1, F - 2, F - 2, (16, 16, 16))
    c.rect(2, F - 5, F - 3, F - 3, (body - 45,) * 3)  # shade at the bottom
    if face == "front":
        for x0 in (10, 19):  # eyes
            c.rect(x0, 8, x0 + 2, 14, (16, 16, 16))
        c.rect(8, 19, 23, 21, (16, 16, 16))  # smile
        c.rect(7, 17, 8, 19, (16, 16, 16))
        c.rect(23, 17, 24, 19, (16, 16, 16))
    return c


def make_toy_block():
    faces = {"front": toy_face("front"), "top": toy_face("top"),
             "bottom": toy_face("side")}
    for n in ("right", "back", "left"):
        faces[n] = toy_face("side")
    save("objects/toy_block.png", box_atlas(faces), "box")


def ice_face(seed):
    rng = random.Random(seed)
    c = Canvas(F, F, (150, 210, 235))
    for y in range(F):
        for x in range(F):
            if rng.random() < 0.08:
                c.set(x, y, (170, 225, 245))
    c.outline(0, 0, F - 1, F - 1, (60, 120, 170))
    c.outline(1, 1, F - 2, F - 2, (205, 240, 255))
    for i in range(6, 16):  # glints
        c.set(i, 22 - i, (245, 252, 255))
        c.set(i + 1, 22 - i, (205, 240, 255))
    for i in range(18, 24):
        c.set(i, 44 - i, (245, 252, 255))
    return c


def make_ice_cube():
    faces = {n: ice_face(i) for i, n in
             enumerate(["front", "right", "back", "left", "top", "bottom"])}
    save("objects/ice_cube.png", box_atlas(faces), "box")


# ------------------------------------------------------------- cylinders --

def cylinder_texture(side_fn, cap_fn):
    c = Canvas(64, 64)
    for y in range(32):
        for x in range(64):
            c.set(x, y, side_fn(x, y))
    for ox in (0, 32):
        for y in range(32):
            for x in range(32):
                dx, dy = x - 15.5, y - 15.5
                c.set(ox + x, 32 + y, cap_fn(math.hypot(dx, dy), dx, dy, ox == 32))
    return c.img


def make_barrel():
    steel, steel_dark, steel_hi = (110, 112, 120), (60, 62, 70), (160, 164, 172)

    def side(x, y):
        if y in (0, 31):
            return WOOD["out"]
        for top in (4, 25):  # hoops
            if top <= y <= top + 2:
                return steel_hi if y == top else (steel_dark if y == top + 2 else steel)
        if x % 8 == 7:
            return WOOD["dark"]
        base = WOOD["light"] if (x // 8) % 2 else WOOD["mid"]
        if 13 <= y <= 18 and x % 8 in (2, 3):  # belly highlight
            return WOOD["hi"]
        return base

    def cap(r, dx, dy, bottom):
        if r > 15.5:
            return WOOD["out"]
        if r > 14.0:
            return steel
        if r > 12.8:
            return WOOD["out"]
        if not bottom and 4 <= dx <= 6 and -2 <= dy <= 0:
            return (30, 20, 16)  # bung hole
        return WOOD["dark"] if int(dy + 16) % 6 == 5 else (
            WOOD["mid"] if int(dy + 16) // 6 % 2 else WOOD["light"])

    save("objects/barrel.png", cylinder_texture(side, cap), "cylinder")


def make_drum():
    paint, paint_dark, paint_hi = (226, 132, 36), (170, 88, 20), (250, 182, 90)
    steel, steel_dark = (150, 152, 158), (90, 92, 100)

    def side(x, y):
        if y in (0, 31):
            return (60, 34, 14)
        if y in (1, 30):
            return steel
        if y in (10, 21):
            return paint_dark  # ribs
        if y in (9, 20):
            return paint_hi
        if x % 32 in (6, 7):
            return paint_hi  # a highlight running down
        return paint

    def cap(r, dx, dy, bottom):
        if r > 15.5:
            return (60, 34, 14)
        if r > 14.5:
            return steel_dark
        if abs(r - 9.5) < 0.6:
            return steel_dark
        if not bottom and math.hypot(dx - 6, dy + 6) < 2.2:
            return (40, 40, 46)  # bung
        return steel

    save("objects/drum.png", cylinder_texture(side, cap), "cylinder")


# ----------------------------------------------------------------- balls --

SW, SH = 128, 64


def sphere_dirs():
    """Unit direction of every texel, matching makeSphere's world map."""
    s = (np.arange(SW) + 0.5) / SW * 2 * math.pi
    t = (np.arange(SH) + 0.5) / SH * math.pi
    around, polar = np.meshgrid(s, t)
    return np.stack([np.sin(polar) * np.cos(around), np.cos(polar),
                     np.sin(polar) * np.sin(around)], axis=-1)


def save_sphere(name, colours):
    img = Image.fromarray(np.concatenate(
        [colours.astype(np.uint8), np.full((SH, SW, 1), 255, np.uint8)], axis=-1),
        "RGBA")
    save(name, img, "sphere")


def fill(shape_mask, colour, out):
    out[shape_mask] = colour


def make_soccer():
    d = sphere_dirs()
    phi = (1 + 5 ** 0.5) / 2
    ico = []
    for a in (-1, 1):
        for b in (-phi, phi):
            ico += [(0, a, b), (a, b, 0), (b, 0, a)]
    ico = np.array(ico, float)
    ico /= np.linalg.norm(ico, axis=1, keepdims=True)
    faces = []
    for i in range(12):
        for j in range(i + 1, 12):
            for k in range(j + 1, 12):
                if all(np.dot(ico[p], ico[q]) > 0.4 for p, q in ((i, j), (j, k), (i, k))):
                    f = ico[i] + ico[j] + ico[k]
                    faces.append(f / np.linalg.norm(f))
    centres = np.concatenate([ico, np.array(faces)])  # 12 pentagons, 20 hexagons
    dots = d @ centres.T
    order = np.argsort(-dots, axis=-1)
    best = np.take_along_axis(dots, order[..., :1], -1)[..., 0]
    second = np.take_along_axis(dots, order[..., 1:2], -1)[..., 0]
    nearest = order[..., 0]
    out = np.zeros((SH, SW, 3))
    out[:] = (236, 238, 240)
    out[nearest < 12] = (30, 32, 40)
    out[(best - second) < 0.018] = (70, 72, 80)  # seams
    save_sphere("objects/soccer_ball.png", out)


def make_basketball():
    d = sphere_dirs()
    out = np.zeros((SH, SW, 3))
    out[:] = (222, 118, 40)
    rng = np.random.default_rng(2)
    out[rng.random((SH, SW)) < 0.12] = (200, 100, 32)  # pebbles
    w = 0.045
    lines = (np.abs(d[..., 0]) < w) | (np.abs(d[..., 1]) < w) | \
        (np.abs(np.abs(d[..., 2]) - 0.72) < w)
    out[lines] = (40, 22, 16)
    save_sphere("objects/basketball.png", out)


def seam_distance(d, a=0.75, b=0.25):
    """Angle-like distance to a tennis/baseball seam curve."""
    t = np.linspace(0, 2 * math.pi, 720, endpoint=False)
    c = math.sqrt(4 * a * b)
    curve = np.stack([a * np.cos(t) + b * np.cos(3 * t),
                      a * np.sin(t) - b * np.sin(3 * t), c * np.sin(2 * t)], -1)
    curve /= np.linalg.norm(curve, axis=1, keepdims=True)
    dots = d.reshape(-1, 3) @ curve.T
    best = dots.max(axis=1).reshape(SH, SW)
    idx = dots.argmax(axis=1).reshape(SH, SW)
    return 1 - best, idx


def make_tennis():
    d = sphere_dirs()
    out = np.zeros((SH, SW, 3))
    out[:] = (196, 222, 70)
    rng = np.random.default_rng(3)
    out[rng.random((SH, SW)) < 0.15] = (176, 204, 56)  # felt
    dist, _ = seam_distance(d)
    out[dist < 0.012] = (245, 245, 230)
    save_sphere("objects/tennis_ball.png", out)


def make_baseball():
    d = sphere_dirs()
    out = np.zeros((SH, SW, 3))
    out[:] = (238, 234, 222)
    dist, idx = seam_distance(d)
    out[dist < 0.006] = (200, 196, 186)
    stitches = (dist > 0.006) & (dist < 0.02) & ((idx // 12) % 2 == 0)
    out[stitches] = (196, 40, 36)
    save_sphere("objects/baseball.png", out)


def make_beach_ball():
    d = sphere_dirs()
    colours = [(52, 120, 220), (240, 240, 240), (236, 70, 120),
               (250, 210, 50), (60, 190, 210), (150, 80, 200)]
    lon = (np.arctan2(d[..., 2], d[..., 0]) + 2 * math.pi) % (2 * math.pi)
    gore = (lon / (2 * math.pi) * 6).astype(int) % 6
    out = np.array(colours, float)[gore]
    edge = np.abs((lon / (2 * math.pi) * 6) % 1 - 0.5) > 0.47
    out[edge] = (40, 40, 60)
    out[np.abs(d[..., 1]) > 0.93] = (245, 245, 245)  # caps
    out[np.abs(np.abs(d[..., 1]) - 0.93) < 0.015] = (40, 40, 60)
    save_sphere("objects/beach_ball.png", out)


DIGIT_8 = ["0110", "1001", "1001", "0110", "1001", "1001", "0110"]


def make_eight_ball():
    d = sphere_dirs()
    out = np.zeros((SH, SW, 3))
    out[:] = (34, 40, 58)
    # The white disc faces +Z; on it a black 8 (x across, y up).
    near = d[..., 2] > 0
    r = np.hypot(d[..., 0], d[..., 1])
    out[near & (r < 0.36)] = (236, 238, 240)
    rows, cols = len(DIGIT_8), len(DIGIT_8[0])
    gx = ((d[..., 0] + 0.16) / 0.32 * cols).astype(int)
    gy = ((0.22 - d[..., 1]) / 0.44 * rows).astype(int)
    for y in range(rows):
        for x in range(cols):
            if DIGIT_8[y][x] == "1":
                out[near & (gx == x) & (gy == y)] = (24, 24, 30)
    out[near & (np.abs(r - 0.36) < 0.02)] = (110, 116, 130)
    save_sphere("objects/eight_ball.png", out)


def make_rubber_ball():
    d = sphere_dirs()
    out = np.zeros((SH, SW, 3))
    out[:] = (214, 44, 40)
    rng = np.random.default_rng(5)
    out[rng.random((SH, SW)) < 0.1] = (186, 32, 32)
    out[np.abs(d[..., 1]) < 0.035] = (150, 22, 24)  # moulding line
    save_sphere("objects/rubber_ball.png", out)


# ----------------------------------------------------------------- robot --

R = {"out": (24, 25, 30), "dark": (46, 49, 56), "mid": (70, 74, 84),
     "light": (104, 110, 122), "cyan": (60, 225, 240), "cyan_hi": (190, 250, 255),
     "amber": (240, 168, 40), "amber_dark": (170, 104, 20)}


def panel(seed=0):
    c = Canvas(F, F, R["mid"])
    c.outline(0, 0, F - 1, F - 1, R["out"])
    c.rect(1, 1, F - 2, 1, R["light"])
    c.rect(1, F - 2, F - 2, F - 2, R["dark"])
    for x, y in ((3, 3), (F - 4, 3), (3, F - 4), (F - 4, F - 4)):
        c.set(x, y, R["light"])
        c.set(x + 1, y + 1, R["out"])
    return c


def make_robot():
    head = {n: panel() for n in ["front", "right", "back", "left", "top", "bottom"]}
    v = head["front"]  # the visor
    v.rect(5, 9, F - 6, 18, R["out"])
    v.rect(6, 10, F - 7, 17, R["cyan"])
    v.rect(8, 12, F - 9, 13, R["cyan_hi"])
    v.rect(9, 23, 22, 24, R["dark"])  # mouth grille
    for x in range(10, 22, 3):
        v.set(x, 23, R["out"])
    for side in ("right", "left"):  # ear lights
        s = head[side]
        s.rect(11, 9, 20, 20, R["dark"])
        for y in (11, 14, 17):
            s.rect(13, y, 18, y + 1, R["amber"])
    head["top"].rect(13, 13, 18, 18, R["dark"])  # the antenna's base
    head["top"].set(15, 15, R["amber"])
    save("robot/head.png", box_atlas(head), "box")

    body = {n: panel() for n in ["front", "right", "back", "left", "top", "bottom"]}
    g = body["front"]  # chest grille
    g.rect(10, 9, 21, 22, R["out"])
    for x in range(11, 21, 3):
        g.rect(x, 10, x + 1, 21, R["amber"])
        g.rect(x, 10, x, 21, (255, 210, 110))
    g.rect(5, 26, 26, 27, R["dark"])
    for side in ("right", "left", "back"):
        s = body[side]
        for y in range(8, 24, 4):
            s.rect(6, y, F - 7, y + 1, R["dark"])
    save("robot/body.png", box_atlas(body), "box")

    limb = Canvas(F, F, R["dark"])
    limb.outline(0, 0, F - 1, F - 1, R["out"])
    limb.rect(1, 1, 2, F - 2, R["mid"])
    for y in (7, 23):
        limb.rect(1, y, F - 2, y + 1, R["amber"])
        limb.rect(1, y + 2, F - 2, y + 2, R["amber_dark"])
    save("robot/limb.png", box_atlas({n: limb for n in
                                      ["front", "right", "back", "left", "top", "bottom"]}), "box")

    blade = Canvas(F, F, (128, 132, 140))
    blade.outline(0, 0, F - 1, F - 1, R["out"])
    blade.rect(1, 1, F - 2, 2, (176, 180, 188))
    for x in range(F):  # hazard stripes along the bottom edge
        for y in range(23, 29):
            blade.set(x, y, (232, 190, 30) if ((x + y) // 4) % 2 else (30, 30, 34))
    for x in (4, 15, 27):
        blade.set(x, 8, R["out"])
        blade.set(x, 16, R["out"])
    save("robot/blade.png", box_atlas({n: blade for n in
                                       ["front", "right", "back", "left", "top", "bottom"]}), "box")


# ------------------------------------------------------------------ room --

ROOM = {"plank": [(108, 93, 83), (103, 88, 79), (97, 83, 74), (90, 77, 69)],
        "gap": (64, 55, 49), "nail": (48, 41, 37), "wall": (72, 62, 55),
        "wall_light": (90, 77, 69), "trim": (145, 124, 111)}


def make_room_tiles():
    rng = random.Random(11)
    floor = Canvas(64, 64)
    for row in range(8):  # 8-pixel boards, joints staggered
        shade = ROOM["plank"][row % 4]
        joint = (row * 23) % 64
        for y in range(row * 8, row * 8 + 8):
            for x in range(64):
                colour = shade
                if y == row * 8 + 7:
                    colour = ROOM["gap"]
                elif x == joint:
                    colour = ROOM["gap"]
                elif rng.random() < 0.05:
                    colour = ROOM["plank"][(row + 2) % 4]
                floor.set(x, y, colour)
        floor.set((joint + 2) % 64, row * 8 + 3, ROOM["nail"])
        floor.set((joint - 3) % 64, row * 8 + 3, ROOM["nail"])
    save("room/floor.png", floor.img, "tile")

    wall = Canvas(64, 64, ROOM["wall"])
    for x in range(0, 64, 16):  # vertical boards
        for y in range(64):
            wall.set(x, y, (60, 52, 46))
            wall.set(x + 1, y, ROOM["wall_light"])
    for x in range(64):
        wall.set(x, 0, ROOM["trim"])
        wall.set(x, 63, (52, 45, 40))
    save("room/wall.png", wall.img, "tile")


def make_furniture(tileset_path):
    """Furniture fronts cut from the 2D!PIXX tileset; the other faces are
    plain colours taken from the front's edges."""
    sheet = Image.open(tileset_path).convert("RGBA")
    pieces = {
        "room/cabinet.png": (18, 48, 238, 224),
        "room/bookshelf.png": (275, 138, 492, 382),
        "room/drawers.png": (18, 328, 238, 480),
    }
    for name, box in pieces.items():
        front = sheet.crop(box)
        # The body colour: the commonest opaque colour of the front. The
        # front's clear pixels (around the plant, say) get it too: a box has
        # no holes.
        colours = [c for _, c in sorted(front.getcolors(1 << 20), reverse=True)
                   if c[3] == 255]
        body = colours[0]
        solid = Image.new("RGBA", front.size, body)
        solid.alpha_composite(front)
        cell = 64
        atlas = Image.new("RGBA", (3 * cell, 2 * cell), body)
        atlas.paste(solid.resize((cell, cell), Image.LANCZOS), (0, 0))
        top = tuple(max(0, v - 18) for v in body[:3]) + (255,)
        atlas.paste(Image.new("RGBA", (cell, cell), top), (cell, cell))
        save(name, atlas, "box")
    flat = {
        "room/rug.png": (40, 812, 470, 1108),
        "room/window.png": (384, 384, 768, 742),
        "room/door.png": (768, 622, 896, 770),
        "room/painting.png": (274, 486, 364, 558),
        "room/clock.png": (287, 638, 349, 694),
    }
    for name, box in flat.items():
        save(name, sheet.crop(box), "picture")



# ---------------------------------------------------------------- rubble --
# The demo scenarios' generated debris (P10.1): light, so each piece's own
# colour tints it a little differently.

def concrete_face(seed):
    rng = random.Random(seed)
    base, dark, light = (200, 198, 192), (150, 148, 142), (226, 224, 218)
    c = Canvas(F, F, base)
    for y in range(F):
        for x in range(F):
            r = rng.random()
            if r < 0.10:
                c.set(x, y, dark)
            elif r < 0.18:
                c.set(x, y, light)
    # A crack wandering across, and a few holes from the gravel.
    x, y = rng.randrange(4, F - 4), 1
    while y < F - 1:
        c.set(x, y, (110, 108, 104))
        x = max(1, min(F - 2, x + rng.choice((-1, 0, 0, 1))))
        y += 1
    for _ in range(4):
        hx, hy = rng.randrange(3, F - 4), rng.randrange(3, F - 4)
        c.rect(hx, hy, hx + 1, hy + 1, (128, 126, 120))
    c.outline(0, 0, F - 1, F - 1, (96, 94, 90))
    return c


def make_concrete():
    faces = {n: concrete_face(10 + i) for i, n in
             enumerate(["front", "right", "back", "left", "top", "bottom"])}
    save("rubble/concrete.png", box_atlas(faces), "box")


def plank_face(seed, end=False):
    c = Canvas(F, F, WOOD["light"])
    if end:  # the cut end: rings
        for y in range(F):
            for x in range(F):
                ring = int(math.hypot(x - 15.5, y - 15.5)) % 4
                c.set(x, y, WOOD["mid"] if ring == 0 else WOOD["light"])
    else:  # grain along the board's length
        planks(c, 0, 0, F - 1, F - 1, horizontal=True, width=8,
               rng=random.Random(seed))
    c.outline(0, 0, F - 1, F - 1, WOOD["out"])
    return c


def make_plank():
    faces = {"front": plank_face(1, end=True), "back": plank_face(2, end=True),
             "right": plank_face(3), "left": plank_face(4),
             "top": plank_face(5), "bottom": plank_face(6)}
    save("rubble/plank.png", box_atlas(faces), "box")


def make_pipe():
    metal, metal_dark, metal_hi = (178, 182, 188), (120, 124, 132), (222, 226, 230)
    rust = (170, 96, 60)
    rng = random.Random(7)
    spots = {(rng.randrange(64), rng.randrange(32)) for _ in range(40)}

    def side(x, y):
        if y in (0, 31) or 2 <= y <= 3 or 28 <= y <= 29:  # flanges at the ends
            return metal_dark
        if (x, y) in spots:
            return rust
        if x % 16 in (5, 6):
            return metal_hi
        return metal if (x // 16) % 2 else (190, 194, 200)

    def cap(r, dx, dy, bottom):
        if r > 15.5:
            return metal_dark
        if r > 11.0:
            return metal
        return (40, 40, 46)  # hollow

    save("rubble/pipe.png", cylinder_texture(side, cap), "cylinder")


def main():
    make_concrete()
    make_plank()
    make_pipe()
    make_crate()
    make_drawer_box()
    make_bench()
    make_toy_block()
    make_ice_cube()
    make_barrel()
    make_drum()
    make_soccer()
    make_basketball()
    make_tennis()
    make_baseball()
    make_beach_ball()
    make_eight_ball()
    make_rubber_ball()
    make_robot()
    make_room_tiles()
    make_furniture(TILESET)
    path = ASSETS / "manifest.json"
    path.write_text(json.dumps(dict(sorted(manifest.items())), indent=1) + "\n")
    print(f"{len(manifest)} textures written to {ASSETS}")


if __name__ == "__main__":
    main()
