"""Draw a screenshot with the control panel and check the panel is there.

Usage: check_panel.py <rubblesim executable> <output.ppm>

The panel's exact pixels depend on Dear ImGui's font and style, so this only
checks what must hold: the panel's blue title bar in the top-left corner, its
dark body below, and the scene unchanged where the panel isn't.
"""

import subprocess
import sys

app, image = sys.argv[1:]
subprocess.run([app, "--panel", "--screenshot", image], check=True)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()


def pixel(x, y):
    start = (y * width + x) * 3
    return tuple(data[start : start + 3])


# Title bar: ImGui's dark style draws the focused title bar blue.
r, g, b = pixel(200, 20)
assert b > r + 40 and b > 90, f"title bar pixel is {(r, g, b)}, expected blue"

# Body: dark and nearly opaque, darker than the sky behind it.
r, g, b = pixel(245, 75)  # right of the "Tick" line
assert max(r, g, b) < 30, f"panel body pixel is {(r, g, b)}, expected dark"

# Outside the panel the scene is untouched: the sky in the top-right corner.
assert pixel(width - 1, 0) == (20, 26, 31), pixel(width - 1, 0)
print("panel ok")
