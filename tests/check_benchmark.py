"""Check the benchmark mode (P8.2).

Usage: check_benchmark.py <rubblesim executable> <scenario>

- headless (simulation only) and drawn (offscreen) both report the ticks
  measured and the warm-up dropped, as asked;
- a drawn frame includes the simulation, so it takes at least as long;
- both run the real simulation: their final state hash equals a plain
  headless run of the same number of ticks (warm-up + measured);
- nothing interactive is printed (no "Scripted run" prompt);
- --csv (P8.3) writes one row per measured frame with consistent times
  (total >= simulation + render, broadphase + contacts <= simulation),
  render time and draw calls only when drawn, ticks in order, and the
  run's scenario, seed, mode, build and hardware on every row;
- the printed summary (P8.4) agrees with the CSV: the same p50, p95 and
  max frame and average fps, worked out here with Python's own
  percentiles (statistics.quantiles, "inclusive" = the same definition).
"""

import csv
import pathlib
import re
import statistics
import subprocess
import sys
import tempfile

app, scenario = sys.argv[1:]
WARMUP, TICKS = 60, 240


def run(*args):
    done = subprocess.run([app, "--scenario", scenario, *args],
                          capture_output=True, text=True, check=True)
    return done.stdout


def value(text, pattern):
    return float(re.search(pattern, text).group(1))


failures = []
plain = run("--headless", "--ticks", str(WARMUP + TICKS))
expected = re.search(r"state hash (\w+)", plain).group(1)
folder = tempfile.mkdtemp()
for mode in (["--headless"], []):
    table = pathlib.Path(folder) / f"bench{len(mode)}.csv"
    out = run("--benchmark", *mode, "--warmup", str(WARMUP), "--ticks",
              str(TICKS), "--csv", str(table))
    name = "headless" if mode else "drawn"
    frame = value(out, r"frame +([0-9.]+) ms")
    simulation = value(out, r"simulation ([0-9.]+) ms")
    print(f"{name}: frame {frame} ms, simulation {simulation} ms")
    if f"ticks      {TICKS} measured after {WARMUP} warm-up ticks" not in out:
        failures.append(f"{name}: wrong tick counts:\n{out}")
    if re.search(r"state hash (\w+)", out).group(1) != expected:
        failures.append(f"{name}: the benchmark's world differs from a "
                        "plain run's")
    if "Scripted run" in out:
        failures.append(f"{name}: printed the interactive prompt")
    if simulation <= 0.0 or frame < simulation:
        failures.append(f"{name}: frame {frame} ms < simulation "
                        f"{simulation} ms")
    with open(table, newline="") as file:
        rows = list(csv.DictReader(file))
    if len(rows) != TICKS:
        failures.append(f"{name}: {len(rows)} CSV rows, expected {TICKS}")
    for i, row in enumerate(rows):
        f = {k: float(row[k]) for k in ("total_ms", "simulation_ms",
                                         "broadphase_ms", "contact_ms",
                                         "render_ms")}
        problems = []
        if int(row["frame"]) != i:
            problems.append("frame numbers out of order")
        if int(row["tick"]) != WARMUP + 1 + i:
            problems.append(f"tick {row['tick']}")
        if f["total_ms"] + 0.002 < f["simulation_ms"] + f["render_ms"]:
            problems.append("total under simulation + render")
        if f["broadphase_ms"] + f["contact_ms"] > f["simulation_ms"] + 0.002:
            problems.append("the step's parts exceed the step")
        drawn = not mode
        if drawn != (f["render_ms"] > 0) or drawn != (int(row["draw_calls"]) > 0):
            problems.append("render time or draw calls don't match the mode")
        if row["mode"] != ("headless" if mode else "drawn") or \
                row["engine"] != "box" or row["seed"] != "1100" or \
                row["scenario"] != "Benchmark 100" or not row["hardware"] or \
                row["build_type"] not in ("debug", "optimised"):
            problems.append(f"run details wrong: {row}")
        if problems:
            failures.append(f"{name} row {i}: {'; '.join(problems)}")
            break
    frames = [float(row["total_ms"]) for row in rows]
    cuts = statistics.quantiles(frames, n=100, method="inclusive")
    ours = re.search(r"summary    (\d+) frames: ([0-9.]+) fps; frame p50 "
                     r"([0-9.]+) ms, p95 ([0-9.]+) ms, max ([0-9.]+) ms", out)
    if not ours:
        failures.append(f"{name}: no summary line")
    else:
        count, fps, p50, p95, most = (float(g) for g in ours.groups())
        python = {"p50": cuts[49], "p95": cuts[94], "max": max(frames),
                  "fps": 1000 * len(frames) / sum(frames)}
        print(f"{name}: summary p50 {p50} p95 {p95} max {most} fps {fps}; "
              f"from the CSV {python}")
        # The CSV rounds to a microsecond, so allow a little more.
        for label, mine, theirs, slack in (("p50", p50, python["p50"], 0.002),
                                           ("p95", p95, python["p95"], 0.002),
                                           ("max", most, python["max"], 0.002),
                                           ("fps", fps, python["fps"],
                                            0.01 * python["fps"])):
            if abs(mine - theirs) > slack:
                failures.append(f"{name}: {label} {mine} but the CSV gives "
                                f"{theirs:.4f}")
        if count != TICKS:
            failures.append(f"{name}: summary of {count} frames")
    if not mode:
        if "drawn offscreen at 1280 x 720" not in out:
            failures.append("drawn: doesn't say it drew")
        if frame <= simulation:
            failures.append("drawn: drawing took no time")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("benchmark mode OK")
