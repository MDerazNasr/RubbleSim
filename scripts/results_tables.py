#!/usr/bin/env python3
"""The scope's three results tables in docs/results.md (P10.6) and the
README (P10.8).

Usage:
  scripts/results_tables.py measure   run the scenarios and an export with
                                      the optimised build, save the numbers
                                      in benchmarks/results/, then rewrite
                                      the tables
  scripts/results_tables.py           rewrite the tables from the saved CSVs
  scripts/results_tables.py --check   fail if a table in docs/results.md or
                                      the README doesn't match the saved CSVs
                                      (the tests run this)

The tables:
  1. Scenario summary  <- benchmarks/results/scenarios.csv (headless runs)
  2. Performance       <- benchmarks/results/summary.csv (run_benchmark.sh)
  3. Export summary    <- benchmarks/results/exports.csv (one export run)

Each sits between <!-- results-<name>:start --> and <!-- results-<name>:end -->
markers, so the prose around them is written by hand and kept. Single
numbers quoted in the technical report sit in <!-- n:NAME -->...<!-- /n -->
markers and are filled in the same way, so re-measuring updates them too.

Settings (environment variables), for "measure":
  RUBBLESIM_BIN=path   use this rubblesim instead of the Release build
  RUNS=3               headless runs per scenario (the time is the median)
"""

import csv
import json
import os
import pathlib
import re
import statistics
import subprocess
import sys
import tempfile
from collections import defaultdict

ROOT = pathlib.Path(__file__).resolve().parent.parent
RESULTS = ROOT / "benchmarks/results"
# Every file holding the tables: the results document and the README.
DOCS = [ROOT / "docs/results.md", ROOT / "README.md"]
# Documents with single numbers in running text, in n:NAME markers (P10.10).
NUMBER_DOCS = [ROOT / "docs/technical_report.md"]

# The scope's four scenarios, in its order.
SCENARIOS = [
    ("Blocked doorway", "configs/blocked_doorway.json"),
    ("Stack collapse", "configs/stack_collapse.json"),
    ("Narrow path", "configs/narrow_path.json"),
    ("Pipe and plank jam", "configs/pipe_plank_jam.json"),
]
EXPORT_DEMO = "doorway"

# The export kinds in the scope's order, with the names the tables use.
EXPORT_KINDS = [
    ("sensor_render", "Sensor render (shared by the three images)"),
    ("rgb", "RGB"),
    ("depth", "Depth"),
    ("object_id", "Object ID mask"),
    ("occupancy", "Occupancy map"),
    ("contact_heatmap", "Contact heatmap"),
    ("poses", "Pose JSON"),
    ("contacts", "Contacts JSON"),
    ("replay", "Replay JSON"),
]


# ---------------------------------------------------------------- measuring

def rubblesim():
    if os.environ.get("RUBBLESIM_BIN"):
        return os.environ["RUBBLESIM_BIN"]
    print("==> Building the optimised version (build-release/)")
    configure = ["cmake", "-S", ".", "-B", "build-release",
                 "-DCMAKE_BUILD_TYPE=Release"]
    if os.environ.get("RUBBLESIM_PYTHON"):
        configure.append(
            "-DRUBBLESIM_PYTHON_EXECUTABLE=" + os.environ["RUBBLESIM_PYTHON"])
    subprocess.run(configure, cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    subprocess.run(["cmake", "--build", "build-release", "--target",
                    "rubblesim", "-j", str(os.cpu_count() or 4)],
                   cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    return str(ROOT / "build-release/rubblesim")


def parse_headless(text):
    """The numbers the tables need from a --headless report."""
    def find(pattern):
        match = re.search(pattern, text, re.M)
        if not match:
            sys.exit(f"no line matching {pattern!r} in:\n{text}")
        return match

    ticks = int(find(r"^ticks\s+(\d+)").group(1))
    stepping = float(find(r"^stepping\s+([\d.]+) ms").group(1))
    objects = find(r"^metrics\s+objects (\d+) free, (\d+) static")
    contacts = find(r"^metrics\s+contacts (\d+) pairs now, peak (\d+)")
    # Either "settled X s later", or "still moving at T s" when something
    # was still moving at the end of the run (recorded as no settling time).
    settled = find(r"^settling\s+moved at ([\d.]+) s, (?:settled ([\d.]+) s "
                   r"later \(at [\d.]+ s\)|still moving at [\d.]+ s)")
    path = re.search(r"^path\s+(.+?): .*\(([\d.]+)%\)$", text, re.M)
    return {
        "ticks": ticks,
        "seconds": float(find(r"^ticks\s+\d+ \(([\d.]+) s").group(1)),
        "tick_ms": stepping / ticks,
        "free_objects": int(objects.group(1)),
        "static_objects": int(objects.group(2)),
        "contact_pairs_end": int(contacts.group(1)),
        "contact_pairs_peak": int(contacts.group(2)),
        "settle_after_s": (float(settled.group(2)) if settled.group(2)
                           else ""),
        "first_moved_s": float(settled.group(1)),
        "path": path.group(1) if path else "",
        "path_cleared_pct": float(path.group(2)) if path else "",
        "state_hash": find(r"^state hash (\w+)").group(1),
    }


def measure_scenarios(bin_path, runs):
    rows = []
    for name, config in SCENARIOS:
        engine = re.search(r'"physics"\s*:\s*"(\w+)"',
                           (ROOT / config).read_text()).group(1)
        reports = []
        for _ in range(runs):
            done = subprocess.run(
                [bin_path, "--scenario", config, "--headless"], cwd=ROOT,
                check=True, capture_output=True, text=True)
            reports.append(parse_headless(done.stdout))
        hashes = {r["state_hash"] for r in reports}
        if len(hashes) != 1:
            sys.exit(f"{name}: runs differ ({hashes}); not deterministic")
        row = dict(reports[0])
        row["tick_ms"] = round(
            statistics.median(r["tick_ms"] for r in reports), 6)
        rows.append({"scenario": name, "config": config, "engine": engine,
                     "runs": runs, **row})
        settle = (f"settled {row['settle_after_s']} s after first motion"
                  if row["settle_after_s"] != "" else "still moving at the end")
        print(f"{name}: {row['free_objects']} free objects, {settle}")
    return rows


def measure_export(bin_path):
    with tempfile.TemporaryDirectory(prefix="rubblesim_results.") as tmp:
        env = dict(os.environ, RUBBLESIM_BIN=bin_path)
        subprocess.run(["scripts/export_demo_frames.sh", EXPORT_DEMO, tmp],
                       cwd=ROOT, env=env, check=True,
                       stdout=subprocess.DEVNULL)
        folder = next(pathlib.Path(tmp).glob("scenario_*"))
        with open(folder / "export_stats.csv", newline="") as file:
            timings = list(csv.DictReader(file))
        metadata = json.loads((folder / "metadata.json").read_text())
        replay_bytes = (folder / "replay.json").stat().st_size

    camera = metadata["camera_params"]
    grid = metadata["conventions"]["floor_grid"]
    image = f"{camera['width']} × {camera['height']}"
    floor = (f"{grid['width']} × {grid['depth']} cells of "
             f"{grid['cell_size']:.2f} m")
    sizes = {
        "sensor_render": image + " (three passes)",
        "rgb": image + ", 8-bit RGB",
        "depth": image + ", 16-bit mm",
        "object_id": image + ", 16-bit ids",
        "occupancy": floor,
        "contact_heatmap": floor,
        "poses": f"{metadata['object_count']} objects",
        "contacts": "contacts of that tick",
        "replay": f"{metadata['frame_count']} ticks",
    }
    by_kind = defaultdict(list)
    for row in timings:
        by_kind[row["kind"]].append(row)
    rows = []
    for kind, _ in EXPORT_KINDS:
        if kind == "replay":
            rows.append({"kind": kind, "resolution": sizes[kind], "files": 1,
                         "median_ms": "", "median_bytes": replay_bytes})
            continue
        entries = by_kind[kind]
        rows.append({
            "kind": kind,
            "resolution": sizes[kind],
            "files": len(entries),
            "median_ms": round(
                statistics.median(float(e["ms"]) for e in entries), 3),
            "median_bytes": round(
                statistics.median(int(e["bytes"]) for e in entries)),
        })
    return rows


def write_csv(path, rows):
    with open(path, "w", newline="") as file:
        writer = csv.DictWriter(file, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


# ------------------------------------------------------------------- tables

def read_csv(path):
    with open(path, newline="") as file:
        return list(csv.DictReader(file))


def scenario_table(rows):
    lines = [
        "| Scenario | Engine | Objects (free + static) | Contact pairs "
        "(peak / at end) | Settling time | Path cleared | Sim cost per tick |",
        "| --- | --- | ---: | ---: | ---: | ---: | ---: |",
    ]
    for r in rows:
        engine = "MuJoCo" if r["engine"] == "mujoco" else "Box (ours)"
        cleared = (f"{float(r['path_cleared_pct']):.1f}%"
                   if r["path_cleared_pct"] else "n/a (no path)")
        settle = (f"{float(r['settle_after_s']):.2f} s"
                  if r["settle_after_s"]
                  else f"still moving at {float(r['seconds']):.0f} s")
        lines.append(
            f"| {r['scenario']} | {engine} "
            f"| {r['free_objects']} + {r['static_objects']} "
            f"| {r['contact_pairs_peak']} / {r['contact_pairs_end']} "
            f"| {settle} "
            f"| {cleared} "
            f"| {float(r['tick_ms']) * 1000:.0f} µs |")
    lines.append("")
    lines.append(
        f"One scripted run of each scenario's own length, headless, "
        f"optimised build. Every number but the cost is deterministic: "
        f"{rows[0]['runs']} runs per scenario gave the same state hash, and "
        f"the cost is their median. Regenerate with "
        f"`scripts/results_tables.py measure`.")
    return "\n".join(lines)


def performance_table(rows):
    groups = defaultdict(list)
    for row in rows:
        if row["mode"] == "drawn":
            groups[int(row["objects"])].append(row)

    def median(size, column):
        return statistics.median(float(r[column]) for r in groups[size])

    lines = [
        "| Objects | FPS avg | Frame p50 | Frame p95 | Sim ms "
        "| Broadphase ms | Render ms |",
        "| ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for size in sorted(groups):
        lines.append(
            f"| {size} | {median(size, 'fps'):,.0f} "
            f"| {median(size, 'p50_ms'):.3f} ms "
            f"| {median(size, 'p95_ms'):.3f} ms "
            f"| {median(size, 'simulation_ms'):.3f} "
            f"| {median(size, 'broadphase_ms'):.3f} "
            f"| {median(size, 'render_ms'):.3f} |")
    first = next(iter(groups.values()))[0]
    lines.append("")
    lines.append(
        f"Drawn runs (offscreen, 1280 × 720, waiting for the GPU): median of "
        f"{len(groups[min(groups)])} runs, "
        f"{int(float(first['frames'])):,} frames each, "
        f"{first['build_type']} build, "
        f"{first['hardware'].replace('; ', ', GPU ')}. Same source as the "
        f"README's table: `benchmarks/results/summary.csv`, from "
        f"`scripts/run_benchmark.sh`.")
    return "\n".join(lines)


def human_bytes(count):
    count = float(count)
    if count >= 1024:
        return f"{count / 1024:.1f} KB"
    return f"{count:.0f} B"


def export_table(rows):
    names = dict(EXPORT_KINDS)
    lines = [
        "| Output | Resolution / grid size | Export time (per frame) "
        "| File size (per frame) |",
        "| --- | --- | ---: | ---: |",
    ]
    for r in rows:
        time = (f"{float(r['median_ms']):.2f} ms" if r["median_ms"]
                else "copied once per export")
        size = "no file" if r["kind"] == "sensor_render" else \
            human_bytes(r["median_bytes"])
        if r["kind"] == "replay":
            size += " (once per export)"
        lines.append(f"| {names[r['kind']]} | {r['resolution']} "
                     f"| {time} | {size} |")
    frames = rows[1]["files"]
    lines.append("")
    lines.append(
        f"The blocked doorway's `scripts/export_demo_frames.sh` run: "
        f"{frames} frames, medians over the frames, optimised build. Times "
        f"include encoding and writing the file; the sensor render is the "
        f"three GPU passes and reading them back. From "
        f"`benchmarks/results/exports.csv`.")
    return "\n".join(lines)


def numbers():
    """The single numbers quoted in running text (the technical report),
    by the name in their <!-- n:NAME -->...<!-- /n --> markers."""
    summary = [r for r in read_csv(RESULTS / "summary.csv")
               if r["mode"] == "drawn" and r["objects"] == "500"]

    def median(column):
        return statistics.median(float(r[column]) for r in summary)

    scenarios = {r["scenario"]: r for r in read_csv(RESULTS / "scenarios.csv")}

    def cost_range(engine):
        costs = [float(r["tick_ms"]) * 1000 for r in scenarios.values()
                 if r["engine"] == engine]
        return f"{min(costs):.0f}–{max(costs):.0f}"

    def settle(name):
        value = scenarios[name]["settle_after_s"]
        return f"{float(value):.2f}" if value else "(still moving)"

    return {
        "fps500": f"{median('fps'):,.0f}",
        "p50_500": f"{median('p50_ms'):.3f}",
        "p95_500": f"{median('p95_ms'):.3f}",
        "sim_500": f"{median('simulation_ms'):.3f}",
        "doorway_cleared":
            f"{float(scenarios['Blocked doorway']['path_cleared_pct']):.0f}",
        "doorway_settle": settle("Blocked doorway"),
        "narrow_cleared":
            f"{float(scenarios['Narrow path']['path_cleared_pct']):.1f}",
        "jam_cleared":
            f"{float(scenarios['Pipe and plank jam']['path_cleared_pct']):.1f}",
        "stack_settle": settle("Stack collapse"),
        "box_cost": cost_range("box"),
        "mujoco_cost": cost_range("mujoco"),
    }


NUMBER = re.compile(r"<!-- n:(\w+) -->(.*?)<!-- /n -->")


def fill_numbers(doc, label, stale):
    values = numbers()

    def replace(match):
        name = match.group(1)
        if name not in values:
            sys.exit(f"{label}: no number called {name!r}")
        if match.group(2) != values[name]:
            stale.append(f"{label} (number {name})")
        return f"<!-- n:{name} -->{values[name]}<!-- /n -->"

    return NUMBER.sub(replace, doc)


def tables():
    return {
        "scenarios": scenario_table(read_csv(RESULTS / "scenarios.csv")),
        "performance": performance_table(read_csv(RESULTS / "summary.csv")),
        "exports": export_table(read_csv(RESULTS / "exports.csv")),
    }


def fill(doc, name, table, label):
    start = f"<!-- results-{name}:start -->"
    end = f"<!-- results-{name}:end -->"
    if start not in doc or end not in doc:
        sys.exit(f"{label} has no {start} ... {end} markers")
    before, rest = doc.split(start, 1)
    current, after = rest.split(end, 1)
    return before + start + "\n" + table + "\n" + end + after, current


def main():
    args = sys.argv[1:]
    if args and args[0] == "measure":
        bin_path = rubblesim()
        runs = int(os.environ.get("RUNS", "3"))
        write_csv(RESULTS / "scenarios.csv", measure_scenarios(bin_path, runs))
        write_csv(RESULTS / "exports.csv", measure_export(bin_path))
    stale = []
    for path in DOCS + NUMBER_DOCS:
        label = path.relative_to(ROOT).as_posix()
        doc = path.read_text()
        if path in DOCS:
            for name, table in tables().items():
                # The README shows only some tables; results.md has all.
                if (path != DOCS[0]
                        and f"<!-- results-{name}:start -->" not in doc):
                    continue
                doc, current = fill(doc, name, table, label)
                if current != "\n" + table + "\n":
                    stale.append(f"{label} ({name})")
        doc = fill_numbers(doc, label, stale)
        if "--check" not in args:
            path.write_text(doc)
    if "--check" in args:
        if stale:
            print("tables that don't match benchmarks/results/: "
                  + ", ".join(stale) + "; run scripts/results_tables.py")
            sys.exit(1)
        print("the results tables match benchmarks/results/")
        return
    print("rewrote " + ", ".join(stale) if stale
          else "the results tables were already current")


if __name__ == "__main__":
    main()
