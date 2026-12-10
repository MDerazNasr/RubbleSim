"""Check scripts/results_tables.py's reading of the program's reports
(P10.6). The tables themselves are checked by `results_tables.py --check`;
this checks that "measure" would read the right numbers.

Usage: check_results_tables.py <repository> <rubblesim>

  - each of the four scenarios' headless report (from this build) parses,
    and the numbers that don't depend on the build (objects, ticks, the
    path's name) match benchmarks/results/scenarios.csv;
  - a fixed sample report gives exactly its numbers (each one different,
    so reading the wrong one is caught);
  - a report with no path (stack collapse) gives no path, not a wrong one;
  - a report missing a line is refused, not read as zero.
"""

import csv
import pathlib
import subprocess
import sys

repo = pathlib.Path(sys.argv[1]).resolve()
rubblesim = sys.argv[2]
sys.dont_write_bytecode = True  # no __pycache__ left in scripts/
sys.path.insert(0, str(repo / "scripts"))
import results_tables as tables  # noqa: E402

failures = []


def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        failures.append(what)


with open(repo / "benchmarks/results/scenarios.csv", newline="") as file:
    saved = {row["scenario"]: row for row in csv.DictReader(file)}

check([name for name, _ in tables.SCENARIOS] == list(saved),
      "scenarios.csv has the four scenarios, in order")

reports = {}
for name, config in tables.SCENARIOS:
    done = subprocess.run([rubblesim, "--scenario", config, "--headless"],
                          cwd=repo, capture_output=True, text=True)
    check(done.returncode == 0, f"{name}: runs headless")
    reports[name] = done.stdout
    parsed = tables.parse_headless(done.stdout)
    row = saved.get(name, {})
    for field in ("free_objects", "static_objects", "ticks", "path"):
        check(str(parsed[field]) == row.get(field),
              f"{name}: {field} {parsed[field]!r} as saved "
              f"({row.get(field)!r})")
    check(0 < parsed["contact_pairs_end"] <= parsed["contact_pairs_peak"],
          f"{name}: contacts at the end ({parsed['contact_pairs_end']}) "
          f"within the peak ({parsed['contact_pairs_peak']})")
    if row.get("settle_after_s"):
        check(parsed["settle_after_s"] != "" and
              0 < parsed["settle_after_s"] <= parsed["seconds"],
              f"{name}: settled within the run, as saved")
    check(parsed["tick_ms"] > 0, f"{name}: a cost per tick")

# A fixed report with every number different, so a parser reading the
# wrong group or the wrong percentage is caught whatever this build does.
sample = """\
objects    23
ticks      1200 (10.00 s simulated)
stepping   3.92 ms (broadphase 1.58 ms, contacts 2.02 ms)
path       Corridor: 87.9% free (was 77.8%), cleared 228 of 280 blocked cells (81.4%)
settling   moved at 1.54 s, settled 4.24 s later (at 5.78 s); 15 of 15 objects moved
metrics    objects 15 free, 7 static (and the robot)
metrics    contacts 13 pairs now, peak 17 at 5.60 s
state hash 88ea5e2ed59e460f
"""
expected = {"ticks": 1200, "seconds": 10.0, "tick_ms": 3.92 / 1200,
            "free_objects": 15, "static_objects": 7,
            "contact_pairs_end": 13, "contact_pairs_peak": 17,
            "settle_after_s": 4.24, "first_moved_s": 1.54,
            "path": "Corridor", "path_cleared_pct": 81.4,
            "state_hash": "88ea5e2ed59e460f"}
got = tables.parse_headless(sample)
for field, value in expected.items():
    check(got.get(field) == value,
          f"sample report: {field} is {value!r} (read {got.get(field)!r})")

check(tables.parse_headless(reports["Stack collapse"])["path_cleared_pct"]
      == "", "a report with no path gives no path")
doorway = tables.parse_headless(reports["Blocked doorway"])
check(doorway["path_cleared_pct"] == 100.0,
      "the doorway's path is cleared 100% (the share of blocked cells, "
      "not of all cells)")

unsettled = sample.replace(
    "settled 4.24 s later (at 5.78 s); 15 of 15 objects moved",
    "still moving at 10.00 s; 15 of 15 objects moved so far")
check(tables.parse_headless(unsettled)["settle_after_s"] == "",
      "a run still moving at the end has no settling time, not a wrong one")

broken = "\n".join(line for line in reports["Blocked doorway"].splitlines()
                   if not line.startswith("settling"))
try:
    tables.parse_headless(broken)
    check(False, "a report without its settling line is refused")
except SystemExit:
    check(True, "a report without its settling line is refused")

if failures:
    print(f"{len(failures)} check(s) failed")
    sys.exit(1)
print("all results-table checks passed")
