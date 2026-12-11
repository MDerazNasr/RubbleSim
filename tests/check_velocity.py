"""Draw a falling crate offscreen and check its velocity arrow (P5.4).

Usage: check_velocity.py <rubblesim executable> <scenario> <output.ppm>

The camera looks straight at the crate from the front (yaw 0, pitch 0, 6 m
from (1, 2, 0)). The crate starts at 3 m and falls for 30 steps (0.25 s):
each step adds 9.81 / 120 m/s, then moves by the new speed, so it has fallen
9.81 / 120^2 * (1 + 2 + ... + 30) = 0.32 m and moves at 2.45 m/s. The arrow
starts at its centre and shows half a second of travel: 1.23 m, straight down.
"""

import math
import subprocess
import sys

app, scenario, image = sys.argv[1:]
subprocess.run([app, "--scenario", scenario, "--show", "debug", "--screenshot", image, "--ticks", "30"],
               check=True)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()

TARGET = (1.0, 2.0, 0.0)
DISTANCE = 6.0
FOV = math.radians(60.0)
CYAN = (51, 242, 255)  # velocity arrows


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


x, centre, z = 1.0, 3.0 - 9.81 / 120**2 * sum(range(1, 31)), 0.0
length = 0.5 * 9.81 * 30 / 120
assert colour_near((x, centre - 0.15, z), CYAN), \
    "no arrow just below the centre (hidden inside the crate, or missing)"
assert colour_near((x, centre - length + 0.15, z), CYAN), \
    "the arrow is too short for the crate's speed"
assert not colour_near((x, centre - length - 0.15, z), CYAN), \
    "the arrow is too long for the crate's speed"
assert not colour_near((x, centre + 0.3, z), CYAN), \
    "the arrow points up: it should follow the velocity, down"

# With the velocity overlay hidden (P5.9), no arrow.
subprocess.run([app, "--scenario", scenario, "--show", "debug", "--hide", "velocity", "--screenshot", image,
                "--ticks", "30"], check=True)
with open(image, "rb") as file:
    for _ in range(3):
        file.readline()
    data = file.read()
assert not colour_near((x, centre - 0.15, z), CYAN), "--hide velocity left the arrow"
assert not colour_near((x, centre - length + 0.15, z), CYAN), "--hide velocity left the arrow"
print("Velocity arrows look right")
