"""Draw two stacked crates offscreen after a few steps and check that the
contact between them is drawn (P5.3).

Usage: check_contacts.py <rubblesim executable> <scenario> <output.ppm>

The camera looks straight at the crates from the front (yaw 0, pitch 0, 4 m
from (1, 0.6, 0)), so the contact point, at the centre of the face the crates
share, is at the middle of the picture. It is inside the crates: it only shows
if contacts are drawn on top. The top crate weighs 20 kg, so the bottom one
pushes up on it with 20 * 9.81 / 120 = 1.64 N s each step; the arrow is
0.05 + 0.1 * sqrt(1.64) = 0.18 m long and points up (along the normal).
"""

import math
import subprocess
import sys

app, scenario, image = sys.argv[1:]
subprocess.run([app, "--scenario", scenario, "--screenshot", image, "--ticks", "30"],
               check=True)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()

TARGET = (1.0, 0.6, 0.0)
DISTANCE = 4.0
FOV = math.radians(60.0)
ORANGE = (255, 140, 26)  # the normal arrow
WHITE = (255, 255, 255)  # the contact point's cross


def project(point):
    # Yaw 0, pitch 0: the camera sits on +z looking towards -z.
    x, y, z = (p - t for p, t in zip(point, TARGET))
    scale = height / 2 / math.tan(FOV / 2) / (DISTANCE - z)
    return int(width / 2 + x * scale), int(height / 2 - y * scale)


def colour_near(point, colour):
    """True if the colour is within one pixel of the point's projection."""
    px, py = project(point)
    for y in range(py - 1, py + 2):
        for x in range(px - 1, px + 2):
            start = (y * width + x) * 3
            if all(abs(a - e) <= 2 for a, e in zip(data[start : start + 3], colour)):
                return True
    return False


x, top_of_bottom_crate, z = 1.0, 0.6, 0.0
assert colour_near((x + 0.02, top_of_bottom_crate, z), WHITE), "no contact cross"
assert colour_near((x, top_of_bottom_crate + 0.10, z), ORANGE), \
    "no arrow above the contact (hidden inside the crate, or too short)"
assert not colour_near((x, top_of_bottom_crate - 0.10, z), ORANGE), \
    "the arrow points down: the normal is flipped"
assert not colour_near((x, top_of_bottom_crate + 0.30, z), ORANGE), \
    "the arrow is too long for the contact's strength"
print("Contacts look right")
