"""Check the object-ID mask (P9.4).

Usage: check_ids.py <rubblesim executable> <configs dir> <test data dir> <folder>

tests/data/sensor.json: objects are the floor (0), four walls (1 to 4),
the red crate (5) and the blue crate (6); the mask stores id + 1. Every
pixel must hold one of those values or 0 (nothing): an integer target is
never blended, so no in-between values at edges. The red crate is in the
centre; the mask lines up with the colour image (red pixels are the red
crate's, blue pixels the blue crate's). In the random room, every id in the
mask is a real object.
"""

import pathlib
import re
import struct
import subprocess
import sys
from collections import Counter

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from png_reader import read_png  # noqa: E402

app = sys.argv[1]
configs, data, folder = (pathlib.Path(p) for p in sys.argv[2:5])
folder.mkdir(parents=True, exist_ok=True)


def export(scenario, *extra):
    out = subprocess.run([app, "--scenario", str(scenario), "--screenshot",
                          str(folder / "w.ppm"), "--sensor",
                          str(folder / "rgb.png"), "--ids",
                          str(folder / "ids.pgm"), *extra],
                         check=True, capture_output=True, text=True).stdout
    raw = (folder / "ids.pgm").read_bytes()
    header = re.match(rb"P5\n(\d+) (\d+)\n65535\n", raw)
    width, height = int(header.group(1)), int(header.group(2))
    body = raw[header.end():]
    ids = struct.unpack(f">{width * height}H", body)
    w, h, channels, rows = read_png(folder / "rgb.png")
    assert (w, h) == (width, height)
    return width, height, ids, rows, channels, out


failures = []
width, height, ids, rows, channels, _ = export(data / "sensor.json")
counts = Counter(ids)
print(f"values: {sorted(counts.items())}")
if not set(counts) <= set(range(0, 8)):
    failures.append(f"values outside 0..7: {sorted(set(counts) - set(range(8)))}")
centre = ids[(height // 2) * width + width // 2]
if centre != 6:
    failures.append(f"centre holds {centre}, expected 6 (the red crate)")
mismatched = 0
red_pixels = blue_pixels = 0
for y in range(height):
    for x in range(width):
        r, g, b = rows[y][x * channels:x * channels + 3]
        value = ids[y * width + x]
        if r > 100 and g < 60 and b < 60:
            red_pixels += 1
            mismatched += value != 6
        elif b > 100 and r < 60:
            blue_pixels += 1
            mismatched += value != 7
print(f"red pixels {red_pixels}, blue {blue_pixels}, mismatched {mismatched}")
if red_pixels < 200 or blue_pixels < 50 or mismatched:
    failures.append(f"mask and colour disagree on {mismatched} pixels")
if ids[0] != 0:
    failures.append(f"top-left (background) holds {ids[0]}")

# The random room: ids are objects that exist.
_, _, room_ids, _, _, out = export(configs / "random_room.json", "--seed",
                                   "303", "--ticks", "60")
objects = int(re.search(r'\((\d+) objects\)', out).group(1)) if \
    re.search(r'\((\d+) objects\)', out) else None
largest = max(room_ids)
print(f"random room: {len(set(room_ids))} distinct values, largest "
      f"{largest}, objects {objects}")
if objects is not None and largest > objects:
    failures.append(f"id {largest - 1} in the mask but only {objects} objects")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("object-ID mask OK")
