"""Check instanced drawing (P8.6): draw calls no longer grow with objects.

Usage: check_instancing.py <rubblesim executable> <configs directory>

A drawn benchmark of 50 and of 500 objects must make the same small
number of draw calls per frame (one per batch of mesh and texture, plus
the grid and debug lines), where before instancing it was one per object.
"""

import csv
import pathlib
import subprocess
import sys
import tempfile

app, configs = sys.argv[1], pathlib.Path(sys.argv[2])
calls = {}
with tempfile.TemporaryDirectory() as folder:
    for n in (50, 500):
        summary = pathlib.Path(folder) / f"{n}.csv"
        subprocess.run([app, "--scenario", str(configs / f"bench_{n}.json"),
                        "--benchmark", "--ticks", "30", "--warmup", "5",
                        "--summary", str(summary)], check=True,
                       capture_output=True)
        with open(summary, newline="") as file:
            calls[n] = float(next(csv.DictReader(file))["draw_calls"])
print(f"draw calls per frame: {calls}")
if calls[50] != calls[500] or calls[500] > 12:
    print("draw calls grow with the number of objects")
    sys.exit(1)
print("instancing OK")
