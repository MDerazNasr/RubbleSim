"""Draw the cabin room and check its look (P7.6).

Usage: check_room.py <rubblesim executable> <scenario> <output.ppm>

tests/data/room.json seen from the south, level with the room (yaw 0,
pitch 0, 6 m from (0, 1, 0)): the north wall square on, the floor in front.
Checks that the floor shows repeating planks (several colours, brownish),
the rug lies on it (its mauve, unlike the planks), the walls are boarded
(several colours), and the pictures hang on the north wall: the painting's
light landscape, and the window's light frame against the dark wall.
"""

import math
import subprocess
import sys

app, scenario, image = sys.argv[1:]
result = subprocess.run([app, "--scenario", scenario, "--screenshot", image,
                         "--hide", "bounds", "--hide", "axes"],
                        capture_output=True, text=True, check=True)
assert "warning" not in result.stderr, result.stderr

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    file.readline()
    data = file.read()

TARGET, DISTANCE, FOV = (0.0, 1.0, 0.0), 6.0, math.radians(60.0)


def project(point):
    x, y, z = (p - t for p, t in zip(point, TARGET))
    scale = height / 2 / math.tan(FOV / 2) / (DISTANCE - z)
    return int(width / 2 + x * scale), int(height / 2 - y * scale)


def pixel(point):
    x, y = project(point)
    start = (y * width + x) * 3
    return tuple(data[start:start + 3])


def patch(centre, half):
    """The colours in a small square of the picture around a point."""
    cx, cy = project(centre)
    found = []
    for y in range(cy - half, cy + half):
        for x in range(cx - half, cx + half):
            start = (y * width + x) * 3
            found.append(tuple(data[start:start + 3]))
    return found


NORTH = -4.005  # the north wall's inside, where its pictures hang

floor = patch((2.6, 0.0, 1.6), 12)
assert len(set(floor)) >= 4, f"floor: {len(set(floor))} colours, no planks?"
r, g, b = (sum(c[i] for c in floor) / len(floor) for i in range(3))
assert r > b + 8 and g > b, f"floor isn't wood-coloured: {(r, g, b)}"

rug = pixel((0.0, 0.0, 0.6))
assert rug[0] > rug[1] + 12 and abs(rug[1] - rug[2]) < 8, f"rug {rug}"
assert pixel((2.6, 0.0, 1.6)) != rug

wall = patch((-3.2, 1.5, NORTH), 14)
assert len(set(wall)) >= 3, f"wall: {len(set(wall))} colours, no boards?"
dark = sum(sum(c) for c in wall) / len(wall)

painting = pixel((1.9, 1.15, NORTH))
assert sum(painting) > dark + 150, f"painting {painting} vs wall {dark / 3:.0f}"
frame = pixel((-1.9 + 0.72, 1.05, NORTH))  # the window frame's right side
assert sum(frame) > dark + 60, f"window frame {frame} vs wall {dark / 3:.0f}"
print("room looks right")
