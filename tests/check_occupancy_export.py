"""Check the occupancy export (P9.5): the floor map as a PNG, no window.

Usage: check_occupancy_export.py <rubblesim executable> <configs dir> <folder>

The blocked doorway's scripted run, headless: the PNG must be one pixel per
10 cm cell (10 x 10 m arena: 100 x 100), use only the four state colours,
hold exactly the shares the run prints, show the dividing wall as a band of
occupied cells across the middle (north at the top: rows 0..99 are z = -5
to +5), and show the cleared doorway as free or cleared. The demo scene,
which has no map, is refused.
"""

import pathlib
import re
import subprocess
import sys
from collections import Counter

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from png_reader import read_png  # noqa: E402

app, configs, folder = sys.argv[1], pathlib.Path(sys.argv[2]), \
    pathlib.Path(sys.argv[3])
folder.mkdir(parents=True, exist_ok=True)
COLOURS = {(38, 36, 40): "free", (214, 128, 52): "occupied",
           (70, 150, 240): "robot", (90, 220, 110): "cleared"}
png = folder / "occupancy.png"
out = subprocess.run([app, "--scenario", str(configs / "blocked_doorway.json"),
                      "--headless", "--occupancy", str(png)],
                     check=True, capture_output=True, text=True).stdout
failures = []
width, height, channels, rows = read_png(png)
if (width, height) != (100, 100):
    failures.append(f"{width} x {height}, expected 100 x 100")
cells = [tuple(row[x * channels:x * channels + 3]) for row in rows
         for x in range(width)]
counts = Counter(cells)
unknown = set(counts) - set(COLOURS)
if unknown:
    failures.append(f"colours that aren't states: {unknown}")
printed = dict(re.findall(r"(free|occupied|robot|cleared) ([0-9.]+)%",
                          out.splitlines()[[i for i, l in enumerate(
                              out.splitlines()) if l.startswith(
                              "occupancy  free")][0]]))
for colour, name in COLOURS.items():
    share = 100 * counts[colour] / len(cells)
    if abs(share - float(printed[name])) > 0.051:
        failures.append(f"{name}: {share:.2f}% in the PNG, {printed[name]}% "
                        "printed")


def state(x, z):
    """The state of the cell holding floor point (x, z)."""
    column, row = int((x + 5) / 0.1), int((z + 5) / 0.1)
    return COLOURS.get(cells[row * width + column])


# The dividing wall along z = 0 (x from -5 to -0.8 and 0.8 to 5): occupied.
wall = [state(x / 10, 0.0) for x in range(-45, -10, 5)]
if any(s != "occupied" for s in wall):
    failures.append(f"the dividing wall isn't occupied across the middle: "
                    f"{wall}")
# The doorway itself, cleared by the drive: nothing occupies it.
doorway = [state(x / 10, z / 10) for x in range(-5, 6) for z in range(-8, 9)]
if "occupied" in doorway:
    failures.append("the cleared doorway still has occupied cells")
# The robot finishes north of the wall (z about -2.4): its cells must be in
# the top half of the picture. (The wall alone is symmetric: it can't tell
# a flipped map.)
robot_rows = [i // width for i, c in enumerate(cells)
              if COLOURS.get(c) == "robot"]
if not robot_rows or max(robot_rows) >= height // 2:
    failures.append(f"robot cells in rows {sorted(set(robot_rows))}: the map "
                    "isn't north-up")
print(f"{len(cells)} cells: {dict((COLOURS[c], n) for c, n in counts.items())}")

refused = subprocess.run([app, "--headless", "--ticks", "10", "--occupancy",
                          str(folder / "demo.png")], capture_output=True,
                         text=True)
if refused.returncode == 0 or "needs a scenario" not in refused.stderr:
    failures.append("the demo scene wasn't refused")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("occupancy export OK")
