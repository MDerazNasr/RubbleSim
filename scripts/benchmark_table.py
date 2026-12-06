#!/usr/bin/env python3
"""Turn benchmarks/results/summary.csv into the README's table (P8.7).

Usage:
  scripts/benchmark_table.py            rewrite the table in README.md
  scripts/benchmark_table.py --check    fail if README.md's table doesn't
                                        match summary.csv (the tests run this)

The table sits between two markers in README.md:
  <!-- benchmark-table:start --> ... <!-- benchmark-table:end -->
Each cell is the median of the runs of that size and mode, so one unlucky
run doesn't move it. scripts/run_benchmark.sh calls this at the end, so one
command regenerates the CSVs and the table together.
"""

import csv
import pathlib
import statistics
import sys
from collections import defaultdict

ROOT = pathlib.Path(__file__).resolve().parent.parent
START = "<!-- benchmark-table:start -->"
END = "<!-- benchmark-table:end -->"


def table(summary_path):
    with open(summary_path, newline="") as file:
        rows = list(csv.DictReader(file))
    groups = defaultdict(list)
    for row in rows:
        groups[(int(row["objects"]), row["mode"])].append(row)

    def median(size, mode, column):
        return statistics.median(float(r[column]) for r in groups[(size, mode)])

    sizes = sorted({size for size, _ in groups})
    runs = len(groups[(sizes[0], "headless")])
    first = rows[0]
    drawn_hardware = next(r["hardware"] for r in rows if r["mode"] == "drawn")
    lines = [
        "| Objects | Simulation per step | Steps per second (headless) | "
        "Drawn frame p50 | p95 | max | Frames per second (drawn) | "
        "Draw calls |",
        "| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for size in sizes:
        lines.append(
            f"| {size} "
            f"| {median(size, 'headless', 'simulation_ms'):.3f} ms "
            f"| {median(size, 'headless', 'fps'):,.0f} "
            f"| {median(size, 'drawn', 'p50_ms'):.3f} ms "
            f"| {median(size, 'drawn', 'p95_ms'):.3f} ms "
            f"| {median(size, 'drawn', 'max_ms'):.3f} ms "
            f"| {median(size, 'drawn', 'fps'):,.0f} "
            f"| {median(size, 'drawn', 'draw_calls'):.0f} |")
    lines.append("")
    lines.append(
        f"Median of {runs} runs per cell; {int(float(first['frames'])):,} "
        f"frames per run after a warm-up; {first['build_type']} build; "
        f"CPU {drawn_hardware.replace('; ', ', GPU ')}. Drawn frames are rendered offscreen at "
        "1280 × 720 and wait for the GPU. Regenerate with "
        "`scripts/run_benchmark.sh` (raw frames land in "
        "`benchmarks/results/raw/`).")
    return "\n".join(lines)


def main():
    check = "--check" in sys.argv[1:]
    readme_path = ROOT / "README.md"
    readme = readme_path.read_text()
    if START not in readme or END not in readme:
        sys.exit(f"README.md has no {START} ... {END} markers")
    before, rest = readme.split(START, 1)
    current, after = rest.split(END, 1)
    wanted = "\n" + table(ROOT / "benchmarks/results/summary.csv") + "\n"
    if check:
        if current != wanted:
            print("README.md's benchmark table doesn't match "
                  "benchmarks/results/summary.csv; run "
                  "scripts/benchmark_table.py")
            sys.exit(1)
        print("README benchmark table matches summary.csv")
        return
    readme_path.write_text(before + START + wanted + END + after)
    print("README.md benchmark table updated")


if __name__ == "__main__":
    main()
