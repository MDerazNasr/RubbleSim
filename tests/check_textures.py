"""Draw textured shapes offscreen and check the textures (P7.2).

Usage: check_textures.py <rubblesim executable> <scenario> <output.ppm>

The scene (tests/data/textured.json): a 1 m crate with the built-in
"checker" (8 x 8 squares, light and red-brown) seen square-on from the
front, a ball with the same checker, and a drum whose texture file doesn't
exist. Checks:

- the crate's front face shows exactly two colours (nearest filtering keeps
  every texel a crisp square; smooth filtering would blend them);
- the front face uses the front cell of the box layout, upright: its
  top-left square light, the next one along and the one below dark;
- the ball shows both colours;
- the drum is still drawn, plain grey, and the missing file is reported.
"""

import math
import subprocess
import sys

app, scenario, image = sys.argv[1:]
result = subprocess.run([app, "--scenario", scenario, "--screenshot", image,
                         "--hide", "bounds", "--hide", "axes"],
                        capture_output=True, text=True, check=True)
assert "can't read image" in result.stderr and "no_such_texture.png" in \
    result.stderr, result.stderr

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()

TARGET = (0.0, 0.5, 0.0)
DISTANCE = 3.0
FOV = math.radians(60.0)


def project(point):
    x, y, z = (p - t for p, t in zip(point, TARGET))
    scale = height / 2 / math.tan(FOV / 2) / (DISTANCE - z)
    return int(width / 2 + x * scale), int(height / 2 - y * scale)


def pixel(x, y):
    start = (y * width + x) * 3
    return tuple(data[start:start + 3])


def is_light(c):
    return abs(c[0] - c[1]) < 6 and abs(c[1] - c[2]) < 6 and c[0] > 100


def is_dark(c):
    return c[0] > c[1] + 40 and c[1] < 80


# The crate's front face, z = 0.5, from x -0.5..0.5 and y 0..1, inset a
# little so edges don't count.
left, top = project((-0.5, 1.0, 0.5))
right, bottom = project((0.5, 0.0, 0.5))
colours = {pixel(x, y) for x in range(left + 6, right - 6)
           for y in range(top + 6, bottom - 6)}
assert len(colours) == 2, f"front face has {len(colours)} colours: " \
    f"{sorted(colours)[:6]}... (blended, not crisp?)"
assert any(is_light(c) for c in colours) and any(is_dark(c) for c in colours)


def face(u, v):
    """Pixel at a point of the front face: u across, v down, 0 to 1."""
    return pixel(*project((-0.5 + u, 1.0 - v, 0.5)))


# The face shows 8/3 squares across and 4 down (its third of the width, half
# the height of the 8 x 8 checker).
assert is_light(face(0.15, 0.12)), f"top-left square {face(0.15, 0.12)}"
assert is_dark(face(0.55, 0.12)), f"second square across {face(0.55, 0.12)}"
assert is_dark(face(0.15, 0.37)), f"second square down {face(0.15, 0.37)}"

# The ball: both colours somewhere on it.
bx, by = project((1.4, 0.4, 0.0))
r = int(0.25 * height / 2 / math.tan(FOV / 2) / DISTANCE)
ball = [pixel(x, y) for x in range(bx - r, bx + r) for y in range(by - r, by + r)]
assert any(is_dark(c) for c in ball) and any(is_light(c) for c in ball), \
    "the ball isn't textured"

# The drum: drawn, plain (grey: no red-brown).
dx, dy = project((-1.4, 0.4, 0.0))
drum = [pixel(x, y) for x in range(dx - 20, dx + 20) for y in range(dy - 40, dy + 40)]
assert not any(is_dark(c) for c in drum), "the drum has a texture it shouldn't"
assert sum(1 for c in drum if c[0] > 80) > len(drum) // 2, "the drum is missing"
print("textures look right")
