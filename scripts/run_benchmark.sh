#!/usr/bin/env bash
# Run every benchmark (P8.5): each size, simulation only and drawn, a few
# times, in an optimised (Release) build.
#
# Usage:
#   scripts/run_benchmark.sh [output folder]     default: benchmarks/results
#
# Writes into the output folder:
#   summary.csv              one row per run (scenario, mode, fps, p50, ...)
#   raw/bench_<N>_<mode>_<run>.csv   every measured frame of each run
#
# Settings (environment variables):
#   RUBBLESIM_BIN=path   use this rubblesim instead of building Release
#                        (the tests use the debug build this way)
#   SIZES="50 100"       which benchmark sizes (default: 50 100 250 500)
#   RUNS=3               how many times to run each (default 3)
#   TICKS=1200           measured ticks per run (default: the scenario's
#                        run_seconds); WARMUP=120 ticks dropped first
#
# For honest numbers: plug the laptop in, close other apps, and don't use
# it while this runs (a busy machine measured twice as slow in P8.2).

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

out="${1:-benchmarks/results}"
sizes="${SIZES:-50 100 250 500}"
runs="${RUNS:-3}"
warmup="${WARMUP:-120}"

if [[ -n "${RUBBLESIM_BIN:-}" ]]; then
  bin="$RUBBLESIM_BIN"
else
  echo "==> Building the optimised version (build-release/)"
  configure=(-S . -B build-release -DCMAKE_BUILD_TYPE=Release)
  if [[ -n "${RUBBLESIM_PYTHON:-}" ]]; then
    configure+=(-DRUBBLESIM_PYTHON_EXECUTABLE="$RUBBLESIM_PYTHON")
  fi
  cmake "${configure[@]}" >/dev/null
  cmake --build build-release --target rubblesim -j "$(sysctl -n hw.ncpu 2>/dev/null || nproc)" >/dev/null
  bin=build-release/rubblesim
fi

mkdir -p "$out/raw"
summary="$out/summary.csv"
rm -f "$summary"
ticks_args=()
if [[ -n "${TICKS:-}" ]]; then
  ticks_args=(--ticks "$TICKS")
fi

for size in $sizes; do
  for mode in headless drawn; do
    mode_args=()
    [[ "$mode" == headless ]] && mode_args=(--headless)
    for run in $(seq 1 "$runs"); do
      name="bench_${size}_${mode}_${run}"
      row="$out/raw/$name.summary.csv"
      echo "==> $name"
      "$bin" --scenario "configs/bench_${size}.json" --benchmark \
        ${mode_args[@]+"${mode_args[@]}"} ${ticks_args[@]+"${ticks_args[@]}"} \
        --warmup "$warmup" --csv "$out/raw/$name.csv" --summary "$row" \
        | grep '^summary    [0-9]' || true
      # One header for the whole table, then every run's row.
      if [[ ! -f "$summary" ]]; then
        head -n 1 "$row" > "$summary"
      fi
      tail -n 1 "$row" | sed "s/^/$run,/" >> "$summary.rows"
      rm "$row"
    done
  done
done

# The run number as a first column.
{ sed 's/^/run,/' "$summary"; cat "$summary.rows"; } > "$summary.tmp"
mv "$summary.tmp" "$summary"
rm "$summary.rows"
echo "==> Wrote $summary ($(($(wc -l < "$summary") - 1)) runs) and $out/raw/"

# The README's table comes from the default results only (P8.7), so a quick
# run into another folder never rewrites it. The results tables and the
# technical report's numbers come from the same summary (P10.10).
if [[ "$out" == "benchmarks/results" ]]; then
  python3 scripts/benchmark_table.py
  python3 scripts/results_tables.py
fi
