"""Check scripts/run_benchmark.sh (P8.5), quickly.

Usage: check_run_benchmark.py <rubblesim executable> <repo root> <out dir>

Runs the script with the given (debug) build instead of building Release,
two sizes, two runs each, 120 ticks: summary.csv must hold one row per
size, mode and run, in the summary columns, matching its raw CSVs (frames
per run and their maximum), and nothing else is left behind.
"""

import csv
import os
import pathlib
import shutil
import subprocess
import sys

app, root, out = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
shutil.rmtree(out, ignore_errors=True)
env = dict(os.environ, RUBBLESIM_BIN=app, SIZES="50 100", RUNS="2",
           TICKS="120", WARMUP="20")
readme = (root / "README.md").read_bytes()
subprocess.run([str(root / "scripts/run_benchmark.sh"), str(out)], env=env,
               check=True, capture_output=True, cwd=root)

failures = []
with open(out / "summary.csv", newline="") as file:
    rows = list(csv.DictReader(file))
header = (out / "summary.csv").read_text().splitlines()[0]
if not header.startswith("run,scenario,objects,seed,engine,mode"):
    failures.append(f"summary header: {header}")
keys = {(r["objects"], r["mode"], r["run"]) for r in rows}
wanted = {(n, m, r) for n in ("50", "100") for m in ("headless", "drawn")
          for r in ("1", "2")}
if keys != wanted or len(rows) != len(wanted):
    failures.append(f"summary rows {sorted(keys)}")
for row in rows:
    raw = out / "raw" / f"bench_{row['objects']}_{row['mode']}_{row['run']}.csv"
    with open(raw, newline="") as file:
        frames = list(csv.DictReader(file))
    worst = max(float(f["total_ms"]) for f in frames)
    if int(row["frames"]) != len(frames) != 120:
        failures.append(f"{raw.name}: {len(frames)} frames, summary says "
                        f"{row['frames']}")
    if abs(float(row["max_ms"]) - worst) > 0.002:
        failures.append(f"{raw.name}: max {worst} but summary {row['max_ms']}")
    if (row["mode"] == "drawn") != (float(row["draw_calls"]) > 0):
        failures.append(f"{raw.name}: draw calls don't match the mode")
leftovers = sorted(p.name for p in out.rglob("*")
                   if p.is_file() and p.suffix != ".csv" or
                   p.name.endswith((".summary.csv", ".rows", ".tmp")))
if leftovers:
    failures.append(f"left behind: {leftovers}")
if (root / "README.md").read_bytes() != readme:
    failures.append("a quick run into another folder rewrote README.md")
print(f"{len(rows)} runs summarised")
if failures:
    print("\n".join(failures))
    sys.exit(1)
print("run_benchmark.sh OK")
