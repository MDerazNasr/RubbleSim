"""Run the app's --screenshot mode and check a few pixels of the picture.

Usage: check_screenshot.py <rubblesim executable> <output.ppm>
"""

import subprocess
import sys

app, image = sys.argv[1:]
subprocess.run([app, "--screenshot", image], check=True)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()
assert (width, height) == (1280, 720), (width, height)
assert len(data) == width * height * 3


def check(name, x, y, expected):
    start = (y * width + x) * 3
    actual = tuple(data[start : start + 3])
    close = all(abs(a - e) <= 2 for a, e in zip(actual, expected))
    assert close, f"{name} pixel is {actual}, expected about {expected}"


BACKGROUND = (20, 26, 31)
for x in (0, width - 1):
    for y in (0, height - 1):
        check(f"corner ({x}, {y})", x, y, BACKGROUND)

# Brightness of each visible cube face: 0.25 ambient + 0.75 * cos(angle to light).
CUBE = (0.85, 0.45, 0.20)
LIGHT = (0.4, 1.0, 0.6)
length = sum(v * v for v in LIGHT) ** 0.5


def lit(axis):
    brightness = 0.25 + 0.75 * LIGHT[axis] / length
    return tuple(255 * c * brightness for c in CUBE)


# The line through the picture's centre enters the cube by its +Z face and leaves
# by its -Z face, which is drawn later. Without depth testing -Z would win.
check("centre (+Z face)", width // 2, height // 2, lit(2))
check("top (+Y) face", 640, 280, lit(1))
check("right (+X) face", 710, 400, lit(0))
print("Screenshot looks right")
