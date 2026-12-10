"""Draw a falling crate offscreen and check the trail it leaves (P5.8).

Usage: check_trails.py <rubblesim executable> <scenario> <output.ppm>

The camera looks straight at the crate from the front (yaw 0, pitch 0, 6 m
from (1.5, 2, 0.5)). The crate starts with its centre at 3 m and falls for
45 steps; a sample of its centre is kept every 4 steps, so its trail runs
from 3 m down to the sample at step 44 (2.33 m). The top of the crate is at
2.6 m, so the trail shows above it, in the trail's warm colour, brightest
where it is newest.
"""

import math
import subprocess
import sys

app, scenario, image = sys.argv[1:]
subprocess.run([app, "--scenario", scenario, "--show", "debug", "--screenshot", image, "--ticks", "45"],
               check=True)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()

TARGET = (1.5, 2.0, 0.5)
DISTANCE = 6.0
FOV = math.radians(60.0)


def project(point):
    # Yaw 0, pitch 0: the camera sits on +z looking towards -z.
    x, y, z = (p - t for p, t in zip(point, TARGET))
    scale = height / 2 / math.tan(FOV / 2) / (DISTANCE - z)
    return int(width / 2 + x * scale), int(height / 2 - y * scale)


def warm_near(point):
    """The trail's colour (warm: red over green over blue, bright red)
    within one pixel of the point's projection, or None."""
    px, py = project(point)
    for y in range(py - 1, py + 2):
        for x in range(px - 1, px + 2):
            start = (y * width + x) * 3
            r, g, b = data[start : start + 3]
            if r > 150 and r > g > b + 30:
                return (r, g, b)
    return None


x, z = 1.5, 0.5
newer = warm_near((x, 2.7, z))  # sampled about step 36
older = warm_near((x, 2.95, z))  # sampled about step 12
assert newer, "no trail just above the crate"
assert older, "no trail near where the crate started"
assert newer[0] > older[0], f"the trail doesn't fade with age: {older} then {newer}"
assert not warm_near((x, 3.1, z)), "the trail goes above where the crate started"
assert not warm_near((x + 0.2, 2.8, z)), "trail colour beside the path"
print("Trails look right")
