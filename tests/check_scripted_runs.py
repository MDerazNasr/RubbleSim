"""Check the scripted runs repeat exactly (P7.14).

Usage: check_scripted_runs.py <rubblesim executable> <configs directory>

For each Phase 7 scenario: two headless runs with no --ticks (so its
run_seconds decides how long) in separate processes, and a screenshot run
of the same length (drawing every step's results, like the window), must
print the same measurements: occupancy, the path and its timeline,
settling, and the state hash. A scenario without run_seconds needs --ticks.
"""

import pathlib
import subprocess
import sys
import tempfile

app, configs = sys.argv[1], pathlib.Path(sys.argv[2])
SCENARIOS = {"blocked_doorway.json": 900, "stack_collapse.json": 1200,
             "narrow_path.json": 1200, "pipe_plank_jam.json": 1680}
METRICS = ("occupancy", "path", "over time", "flattest", "settling",
           "metrics", "state hash")


def metrics(*args):
    out = subprocess.run([app, *args], check=True, capture_output=True,
                         text=True).stdout
    return [line for line in out.splitlines() if line.startswith(METRICS)], out


failures = []
with tempfile.TemporaryDirectory() as folder:
    for name, ticks in SCENARIOS.items():
        scenario = str(configs / name)
        first, out = metrics("--scenario", scenario, "--headless")
        second, _ = metrics("--scenario", scenario, "--headless")
        drawn, _ = metrics("--scenario", scenario, "--screenshot",
                           str(pathlib.Path(folder) / "run.ppm"), "--ticks",
                           str(ticks))
        print(f"{name}: {len(first)} lines, "
              f"{next(l for l in first if l.startswith('state hash'))}")
        if f"ticks      {ticks} (" not in out:
            failures.append(f"{name}: didn't run {ticks} ticks by itself")
        if not any(l.startswith("settling   moved at") for l in first):
            failures.append(f"{name}: nothing moved in the scripted run")
        if first != second:
            failures.append(f"{name}: two headless runs differ")
        if first != drawn:
            diff = [(a, b) for a, b in zip(first, drawn) if a != b][:2]
            failures.append(f"{name}: the drawn run differs: {diff}")

done = subprocess.run([app, "--scenario", str(configs / "stack_test.json"),
                       "--headless"], capture_output=True, text=True)
if done.returncode != 2 or "no \"run_seconds\"" not in done.stderr:
    failures.append("a scenario without run_seconds ran without --ticks: "
                    f"{done.returncode} {done.stderr.strip()}")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("scripted runs repeat exactly")
