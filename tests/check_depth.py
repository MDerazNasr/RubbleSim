"""Check the depth export against geometry worked out by hand (P9.3).

Usage: check_depth.py <rubblesim executable> <scenario> <folder>

tests/data/sensor.json has a red crate (an axis-aligned box) and a flat
floor, seen by a known sensor. (The floor is drawn with its top 1 cm below
y = 0, under the grid: SceneBuilder.cpp. The physics floor is at 0.) For a set of pixels this script
casts the ray through the pixel's centre, intersects it with the crate and
the floor, and works out the depth along the camera's viewing direction.
The exported 16-bit PGM must agree to within 2 mm; the background must be
0; the preview PNG must be brighter where things are nearer.
"""

import math
import pathlib
import struct
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from png_reader import read_png  # noqa: E402

app, scenario, folder = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
folder.mkdir(parents=True, exist_ok=True)
EYE, TARGET, FOV, W, H = (1, 2.5, 2.5), (1, 0.25, -1), 50.0, 320, 200
CRATE = ((0.75, 0.0, -1.25), (1.25, 0.5, -0.75))
BLUE = ((2.0, 0.05, -1.2), (2.4, 0.45, -0.8))  # static: placed, not dropped


def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def scale(a, s): return tuple(x * s for x in a)
def add(a, b): return tuple(x + y for x, y in zip(a, b))


def unit(a):
    length = math.sqrt(dot(a, a))
    return scale(a, 1 / length)


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0])


forward = unit(sub(TARGET, EYE))
right = unit(cross(forward, (0, 1, 0)))
up = cross(right, forward)
half = math.tan(math.radians(FOV) / 2)


def ray(px, py):
    """Direction through the centre of pixel (px, py), top-left origin."""
    nx = (px + 0.5) / W * 2 - 1
    ny = 1 - (py + 0.5) / H * 2
    return unit(add(add(forward, scale(right, nx * half * W / H)),
                    scale(up, ny * half)))


def hit_box(direction, box):
    """Distance along the ray to an axis-aligned box (slab method)."""
    near, far = -math.inf, math.inf
    for axis in range(3):
        if abs(direction[axis]) < 1e-12:
            if not box[0][axis] <= EYE[axis] <= box[1][axis]:
                return None
            continue
        t1 = (box[0][axis] - EYE[axis]) / direction[axis]
        t2 = (box[1][axis] - EYE[axis]) / direction[axis]
        near, far = max(near, min(t1, t2)), min(far, max(t1, t2))
    return near if near <= far and near > 0 else None


FLOOR_Y = -0.01


def expected(px, py):
    """(depth in mm along the view axis, which surface) for a pixel."""
    direction = ray(px, py)
    hits = [(t, name) for t, name in ((hit_box(direction, CRATE), "crate"),
                                      (hit_box(direction, BLUE), "blue"))
            if t is not None]
    if direction[1] < 0:  # the floor, inside the arena's walls
        t = (FLOOR_Y - EYE[1]) / direction[1]
        point = add(EYE, scale(direction, t))
        if abs(point[0]) < 2.8 and abs(point[2]) < 2.8:
            hits.append((t, "floor"))
    if not hits:
        return None, None
    t, name = min(hits)
    return dot(scale(direction, t), forward) * 1000, name


def expected_mm(px, py):
    return expected(px, py)[0]


depth_path = folder / "depth.pgm"
subprocess.run([app, "--scenario", scenario, "--screenshot",
                str(folder / "window.ppm"), "--sensor", str(folder / "rgb.png"),
                "--depth", str(depth_path)], check=True, capture_output=True)
data = depth_path.read_bytes()
header = b"P5\n320 200\n65535\n"
failures = []
if not data.startswith(header) or len(data) != len(header) + W * H * 2:
    failures.append(f"PGM header or size wrong: {data[:20]!r}, {len(data)}")


def got_mm(px, py):
    at = len(header) + 2 * (py * W + px)
    return struct.unpack(">H", data[at:at + 2])[0]


checked = 0
worst = 0.0
for py in range(0, H, 9):
    for px in range(0, W, 13):
        want, surface = expected(px, py)
        got = got_mm(px, py)
        if want is None:
            continue
        # Skip pixels beside an edge between two surfaces: there the pixel's
        # centre ray and the rasterizer may disagree on which one it hits.
        if any(expected(px + dx, py + dy)[1] != surface
               for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
            continue
        checked += 1
        worst = max(worst, abs(got - want))
        if abs(got - want) > 2.0:
            failures.append(f"pixel ({px}, {py}): {got} mm, expected "
                            f"{want:.1f} mm")
            if len(failures) > 5:
                break
centre_want = expected_mm(160, 100)
print(f"{checked} pixels checked, worst error {worst:.2f} mm; centre "
      f"{got_mm(160, 100)} mm (expected {centre_want:.1f})")
if checked < 200:
    failures.append(f"only {checked} pixels checked")
if got_mm(160, 0) != 0:
    failures.append(f"background (top centre) is {got_mm(160, 0)} mm, not 0")

# The preview: brighter is nearer.
pw, ph, channels, rows = read_png(folder / "depth.preview.png")
level = lambda x, y: rows[y][x * channels]  # noqa: E731
if (pw, ph) != (W, H):
    failures.append(f"preview is {pw} x {ph}")
elif not level(160, 199) > level(160, 100) > level(160, 0) == 0:
    failures.append(f"preview levels near {level(160, 199)}, crate "
                    f"{level(160, 100)}, background {level(160, 0)}")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("depth OK")
