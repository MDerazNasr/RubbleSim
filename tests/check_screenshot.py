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

# The line through the picture's centre enters the cube by its +Z face and leaves
# by its -Z face, which is drawn later. Without depth testing -Z would win.
check("centre", width // 2, height // 2, (128, 128, 255))
print("Screenshot looks right")
