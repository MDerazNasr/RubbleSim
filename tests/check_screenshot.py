"""Run the app's --screenshot mode and check a few pixels of the picture.

Usage: check_screenshot.py <rubblesim executable> <output.ppm>
"""

import math
import subprocess
import sys

app, image = sys.argv[1:]
subprocess.run([app, "--show", "debug", "--screenshot", image], check=True)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()
assert (width, height) == (1280, 720), (width, height)
assert len(data) == width * height * 3


def check(name, x, y, expected):
    assert 0 <= x < width and 0 <= y < height, f"{name} ({x}, {y}) is off the picture"
    start = (y * width + x) * 3
    actual = tuple(data[start : start + 3])
    close = all(abs(a - e) <= 2 for a, e in zip(actual, expected))
    assert close, f"{name} pixel is {actual}, expected about {expected}"


# Brightness of a face pointing along an axis: 0.25 ambient + 0.75 * cos(angle to light).
CUBE = (0.85, 0.45, 0.20)
LIGHT = (0.4, 1.0, 0.6)
length = sum(v * v for v in LIGHT) ** 0.5


def lit(axis, color=CUBE):
    brightness = 0.25 + 0.75 * LIGHT[axis] / length
    return tuple(255 * c * brightness for c in color)


# The sky shows in the upper corners and the lit floor fills the lower ones.
for x in (0, width - 1):
    check(f"upper corner ({x}, 0)", x, 0, (20, 26, 31))
    check(f"lower corner ({x}, {height - 1})", x, height - 1, lit(1, (0.16, 0.18, 0.20)))

# The line through the picture's centre enters the cube by its +Z face and leaves
# by its -Z face, which is drawn later. Without depth testing -Z would win.
check("centre (+Z face)", width // 2, height // 2, lit(2))
check("top (+Y) face", 640, 280, lit(1))
check("right (+X) face", 710, 400, lit(0))


# Grid lines: project points of the line x = 2 to pixels, with the same camera as
# the app, and look for the line colour within one pixel. The other point is in
# the middle of a grid square, where the background must show through.
def project(point):
    target = (0.0, 0.5, 0.0)
    yaw, pitch, distance, fov = 0.6435, 0.4636, 3.354, 1.0471976
    sin, cos = math.sin, math.cos
    back = (cos(pitch) * sin(yaw), sin(pitch), cos(pitch) * cos(yaw))
    right = (cos(yaw), 0.0, -sin(yaw))
    up = (-sin(pitch) * sin(yaw), cos(pitch), -sin(pitch) * cos(yaw))
    offset = [p - t for p, t in zip(point, target)]
    x, y, z = (sum(o * a for o, a in zip(offset, axis)) for axis in (right, up, back))
    scale = height / 2 / math.tan(fov / 2) / (distance - z)
    return int(width / 2 + x * scale), int(height / 2 - y * scale)


def near_line(point):
    px, py = project(point)
    for y in range(py - 1, py + 2):
        for x in range(px - 1, px + 2):
            start = (y * width + x) * 3
            if all(abs(a - e) <= 2 for a, e in zip(data[start:], (77, 87, 97))):
                return True
    return False


assert near_line((2.0, 0.0, 0.5)), "grid line x = 2 is missing"
assert near_line((2.0, 0.0, -1.5)), "grid line x = 2 is missing further away"
assert not near_line((1.5, 0.0, -0.5)), "grid line in the middle of a square"

# The debug axes (P5.1): the red x axis, 1 cm above the floor, shows where it
# reaches out past the crate. A line is one pixel wide, so look within one
# pixel of where it should be for the axis colour, (1.0, 0.2, 0.2): exactly,
# because a line's colour is unlit. (A line coloured by its own position,
# (1.2, 0.01, 0), would also look red; its green and blue would be 0.)
def reddish_near(point):
    px, py = project(point)
    for y in range(py - 1, py + 2):
        for x in range(px - 1, px + 2):
            start = (y * width + x) * 3
            r, g, b = data[start : start + 3]
            if r == 255 and abs(g - 51) <= 2 and abs(b - 51) <= 2:
                return True
    return False


assert reddish_near((1.2, 0.01, 0.0)), "red x axis is missing past the crate"
assert not reddish_near((1.2, 0.01, 1.0)), "red away from the x axis"
# Inside the crate the axis is hidden: debug lines use the depth test.
assert not reddish_near((0.25, 0.01, 0.0)), "x axis drawn through the crate"

# Bounds (P5.2): the crate is awake at the start, so its bounds are drawn in
# the awake green, (0.3, 1.0, 0.4), along its edges. The top front edge lies
# exactly on two faces; debug lines are nudged towards the camera so they
# still show.
def colour_near(point, expected):
    px, py = project(point)
    for y in range(py - 1, py + 2):
        for x in range(px - 1, px + 2):
            start = (y * width + x) * 3
            if all(abs(a - e) <= 2 for a, e in zip(data[start : start + 3], expected)):
                return True
    return False


AWAKE = (76, 255, 102)
# All along the edge, not just here and there: without the nudge the line
# and the faces fight for each pixel and the line breaks up.
along = [-0.45 + 0.9 * i / 29 for i in range(30)]
missing = [x for x in along if not colour_near((x, 1.0, 0.5), AWAKE)]
assert not missing, f"crate's bounds broken at x = {missing}"
assert not colour_near((0.0, 0.5, 0.5), AWAKE), "bounds line across the face"
# The walls' bounds lie on their faces. Where an edge runs along a face, not
# along the outline, only the nudge towards the camera keeps it showing:
# without it this edge vanished completely. The left wall's bottom inner
# edge (x = -5.01, y = 0), where it is in the picture, in the static grey.
STATIC = (191, 191, 204)
points = [(-5.01, 0.0, -4.0 + 8.0 * i / 39) for i in range(40)]
seen = [p for p in points if 1 <= project(p)[0] < width - 1 and 1 <= project(p)[1] < height - 1]
assert len(seen) >= 20, "the left wall's edge should be in the picture"
missing = [p[2] for p in seen if not colour_near(p, STATIC)]
assert not missing, f"left wall's bounds broken at z = {missing}"

# The inside of the back wall (z = -5) faces +Z.
x, y = project((1.0, 0.5, -5.0))
check("back wall", x, y, lit(2, (0.34, 0.36, 0.40)))
print("Screenshot looks right")
