"""Draw the robot from the front and check it's there (P7.7).

Usage: check_robot.py <rubblesim executable> <scenario> <output.ppm>

tests/data/robot.json: the blade at the middle of the floor pushing towards
-z, the robot behind it; the camera in front, level (yaw 180, pitch 0, 3 m
from (0, 0.6, 0.2)), so it looks along +z and world x runs right to left.
Checks the cyan visor on the head, the amber grille on the chest, the amber
ball on the antenna, the blade's hazard stripes (yellow and black), and
that nothing robot-coloured is drawn when the scenario turns the robot off.
"""

import math
import subprocess
import sys

app, scenario, image = sys.argv[1:]
TARGET, DISTANCE, FOV = (0.0, 0.6, 0.2), 3.0, math.radians(60.0)


def shoot(path, *extra):
    subprocess.run([app, "--scenario", path, "--screenshot", image, "--hide",
                    "bounds", "--hide", "axes", *extra],
                   check=True, capture_output=True)
    with open(image, "rb") as file:
        assert file.readline() == b"P6\n"
        width, height = map(int, file.readline().split())
        file.readline()
        return width, height, file.read()


width, height, data = shoot(scenario)


def project(point):
    # Looking along +z from z = 0.2 - 3: depth grows with z, x is mirrored.
    x, y, z = (p - t for p, t in zip(point, TARGET))
    scale = height / 2 / math.tan(FOV / 2) / (DISTANCE + z)
    return int(width / 2 - x * scale), int(height / 2 - y * scale)


def around(point, half=4):
    cx, cy = project(point)
    return [tuple(data[((y * width + x) * 3):((y * width + x) * 3) + 3])
            for y in range(cy - half, cy + half + 1)
            for x in range(cx - half, cx + half + 1)]


# The robot faces -z, away from the light, so its front is lit only by the
# ambient light (a quarter): colours are judged by their balance, not their
# brightness.
def cyan(c):
    return c[1] > 1.25 * c[0] and c[2] > 1.25 * c[0] and c[1] > 30


def amber(c):
    return c[0] > 2 * c[2] + 10 and c[1] > 1.4 * c[2] + 5


# Heights from RobotModel.cpp: hips 0.42, chest centre 0.68, head centre
# 1.09 (its front at z = 0.27), antenna ball at 1.44.
assert any(cyan(c) for c in around((0.0, 1.11, 0.27))), "no cyan visor"
assert any(amber(c) for c in around((0.0, 0.70, 0.26))), "no amber grille"
assert any(amber(c) for c in around((0.0, 1.44, 0.42), 3)), "no antenna ball"
stripes = around((0.0, 0.06, -0.075), 10)  # the blade's bottom edge, in front
assert any(amber(c) for c in stripes), "no yellow hazard stripes"
assert any(max(c) < 40 for c in stripes), "no black hazard stripes"

# The same scene with the robot off: a plain blade, no visor.
plain = open(scenario).read().replace('"robot": true', '"robot": false')
plain_path = image + ".json"
with open(plain_path, "w") as file:
    file.write(plain)
width, height, data = shoot(plain_path)
assert not any(cyan(c) for c in around((0.0, 1.11, 0.27))), "a visor with no robot"
print("robot looks right")
