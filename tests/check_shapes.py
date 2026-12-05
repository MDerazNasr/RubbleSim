"""Draw the round-shapes scene offscreen and check that balls and capsules
are drawn round (P4.9).

Usage: check_shapes.py <rubblesim executable> <scenario> <output.ppm>

The camera looks straight at the shapes from the front (yaw 0, pitch 0,
8 m from (0, 1.2, 0)). A point just inside a shape's outline must show the
shape's colour; a point outside the round outline but inside the box around
it must not. A cylinder would cover those corners; a capsule drawn as one
stretched ball would miss its sides near the ends.
"""

import math
import subprocess
import sys

app, scenario, image = sys.argv[1:]
subprocess.run([app, "--scenario", scenario, "--screenshot", image], check=True)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()

TARGET = (0.0, 1.2, 0.0)
DISTANCE = 8.0
FOV = math.radians(60.0)


def project(point):
    # Yaw 0, pitch 0: the camera sits on +z looking towards -z.
    x, y, z = (p - t for p, t in zip(point, TARGET))
    scale = height / 2 / math.tan(FOV / 2) / (DISTANCE - z)
    return int(width / 2 + x * scale), int(height / 2 - y * scale)


def pixel(point):
    x, y = project(point)
    start = (y * width + x) * 3
    return tuple(data[start : start + 3])


def is_red(rgb):  # the ball
    r, g, b = rgb
    return r > 2 * g and r > 2 * b


def is_green(rgb):  # the capsule
    r, g, b = rgb
    return g > 2 * r and g > 2 * b


def expect(name, point, test, wanted=True):
    rgb = pixel(point)
    assert test(rgb) == wanted, f"{name}: pixel {project(point)} is {rgb}"


# Points on the plane through the shapes' centres (z = 0); the front of each
# shape is nearer, so its outline on screen is a little larger, never smaller.
ball, r = (-1.0, 0.5), 0.5
expect("ball centre", (ball[0], ball[1], 0), is_red)
expect("ball, just inside its edge", (ball[0] + 0.9 * r, ball[1], 0), is_red)
# 45 degrees out, 0.6 from the centre: outside the ball, inside a cylinder's
# square outline.
d = 0.6 / math.sqrt(2)
for sx in (-1, 1):
    expect("ball's square corner", (ball[0] + sx * d, ball[1] + d, 0), is_red, False)

capsule_x, top, bottom = 1.2, 2.4, 0.0
# The straight part is full width.
expect("capsule middle, near the side", (capsule_x + 0.45, 1.2, 0), is_green)
# At the height of the top ball's centre (0.5 below the top), the capsule is
# still full width; a single ball stretched to 2.4 m would be only 0.48 wide.
expect("capsule near the top, near the side", (capsule_x + 0.45, top - 0.5, 0), is_green)
expect("capsule top, just below", (capsule_x, top - 0.05, 0), is_green)
# The top corners of its bounding box are outside the rounded end.
expect("capsule's top corner", (capsule_x + 0.42, top - 0.08, 0), is_green, False)
expect("capsule's bottom corner", (capsule_x - 0.42, bottom + 0.08, 0), is_green, False)
print("Round shapes look right")
