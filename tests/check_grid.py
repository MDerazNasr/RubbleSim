"""Draw three crates offscreen and check the broadphase cells drawn around
them (P5.5).

Usage: check_grid.py <rubblesim executable> <scenario> <output.ppm>

The camera looks straight at the crates from the front (yaw 0, pitch 0, 5 m
from (0.5, 0.5, 0)). Cells are 1 m cubes. Two crates share cell (1, 0, 0),
from x = 1 to 2, so it is drawn yellow; one crate is alone in cell (-1, 0, 0),
from x = -1 to 0, drawn dim; cell (0, 0, 0) is empty and not drawn. Points
are taken on the cells' front faces (z = 1), nearest the camera. The grid
overlay is off at the start (P5.9), so it is switched on with --show grid; a
second picture with it left off must show no cells.
"""

import math
import subprocess
import sys

app, scenario, image = sys.argv[1:]
subprocess.run([app, "--scenario", scenario, "--show", "grid", "--screenshot", image,
                "--ticks", "10"],
               check=True)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()

TARGET = (0.5, 0.5, 0.0)
DISTANCE = 5.0
FOV = math.radians(60.0)
SHARED = (255, 217, 51)  # a cell holding two or more objects
ALONE = (102, 92, 51)  # a cell holding one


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


# The shared cell: its front face's left, right and top edges.
for point in ((1.0, 0.5, 1.0), (2.0, 0.5, 1.0), (1.5, 1.0, 1.0)):
    assert colour_near(point, SHARED), f"no yellow cell edge at {point}"
    assert not colour_near(point, ALONE), f"shared cell drawn as alone at {point}"
# The lone crate's cell: left and top edges.
for point in ((-1.0, 0.5, 1.0), (-0.5, 1.0, 1.0)):
    assert colour_near(point, ALONE), f"no dim cell edge at {point}"
    assert not colour_near(point, SHARED), f"lone cell drawn as shared at {point}"
# The empty cell between them: no top edge.
for colour in (SHARED, ALONE):
    assert not colour_near((0.5, 1.0, 1.0), colour), "the empty cell is drawn"

# Without --show grid (P5.9): off, so no cell edges.
subprocess.run([app, "--scenario", scenario, "--screenshot", image, "--ticks", "10"],
               check=True)
with open(image, "rb") as file:
    for _ in range(3):
        file.readline()
    data = file.read()
for point in ((1.0, 0.5, 1.0), (-1.0, 0.5, 1.0)):
    for colour in (SHARED, ALONE):
        assert not colour_near(point, colour), "the grid is drawn though it is off"
print("Grid cells look right")
