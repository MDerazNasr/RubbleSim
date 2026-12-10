"""Check the contact heatmap export (P9.6), headless.

Usage: check_heatmap_export.py <rubblesim executable> <configs dir> <folder>

The blocked doorway's scripted run: the PNG is one pixel per cell (100 x
100), every pixel is a colour of the heat ramp, the hottest cells are where
the robot pushed (the rubble in front of the doorway, the doorway, and the
crates it shoved through to the far side: x between -3 and 3, z between
-4.5 and 3), the far corners saw nothing, and the
printed totals are positive. The demo scene is refused.
"""

import pathlib
import re
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from png_reader import read_png  # noqa: E402

app, configs, folder = sys.argv[1], pathlib.Path(sys.argv[2]), \
    pathlib.Path(sys.argv[3])
folder.mkdir(parents=True, exist_ok=True)
png = folder / "heatmap.png"
out = subprocess.run([app, "--scenario", str(configs / "blocked_doorway.json"),
                      "--headless", "--heatmap", str(png)],
                     check=True, capture_output=True, text=True).stdout
failures = []
line = re.search(r"hottest ([0-9.]+) N s, all ([0-9.]+) N s", out)
if not line or float(line.group(1)) <= 0 or float(line.group(2)) <= 0:
    failures.append(f"no heat reported: {line and line.group(0)}")
width, height, channels, rows = read_png(png)
if (width, height) != (100, 100):
    failures.append(f"{width} x {height}, expected 100 x 100")
pixels = [tuple(row[x * channels:x * channels + 3]) for row in rows
          for x in range(width)]
brightness = [sum(p) for p in pixels]
hot = [i for i, b in enumerate(brightness) if b > 300]
print(f"{len(hot)} hot cells of {len(pixels)}; {line and line.group(0)}")
if not hot:
    failures.append("no hot cells at all")
for i in hot:
    x = (i % width) * 0.1 - 5 + 0.05
    z = (i // width) * 0.1 - 5 + 0.05
    if not (-3 < x < 3 and -4.5 < z < 3):
        failures.append(f"a hot cell at ({x:.2f}, {z:.2f}), far from the "
                        "doorway")
        break
corners = [pixels[0], pixels[width - 1], pixels[-width], pixels[-1]]
if any(c != (0, 0, 0) for c in corners):
    failures.append(f"the far corners aren't black: {corners}")
# Ramp colours only: red >= green >= blue on the way from black to white.
off_ramp = [p for p in pixels if not (p[0] >= p[1] >= p[2])]
if off_ramp:
    failures.append(f"colours off the heat ramp: {off_ramp[:3]}")

refused = subprocess.run([app, "--headless", "--ticks", "10", "--heatmap",
                          str(folder / "demo.png")], capture_output=True,
                         text=True)
if refused.returncode == 0 or "needs a scenario" not in refused.stderr:
    failures.append("the demo scene wasn't refused")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("heatmap export OK")
