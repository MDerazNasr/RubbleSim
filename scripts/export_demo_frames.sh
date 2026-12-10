#!/usr/bin/env bash
# Export a demo's sensor frames (P10.2): runs the demo without a window,
# records it, then replays the recording and saves every output of evenly
# spaced ticks (camera picture, depth, object ids, floor map, contact heat
# map, poses, contacts) in the scope's folder layout. The export checks
# itself; the script fails if anything is missing or inconsistent.
#
# Usage:
#   scripts/export_demo_frames.sh [demo] [output folder]
#   demo: doorway (default), stack, narrow, jam, objects, room or a .json
#   output folder: default output/
#
# Writes <output>/scenario_NNNN/ (the next free number):
#   frames/<kind>/frame_<tick>.*, metadata.json, replay.json,
#   benchmark.csv, export_stats.csv
#
# Settings (environment variables):
#   FRAMES=10            how many frames, from the first tick to the last
#   TICKS=720            how long to run a demo without a scripted length
#                        ("run_seconds"); scripted demos run their length
#   SEED=N               the seed, for "room" (it picks a fresh one each run)
#   RUBBLESIM_BIN=path   use this rubblesim instead of building Release

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
source scripts/demo_list.sh

demo="${1:-doorway}"
out="${2:-output}"
frames="${FRAMES:-10}"
if ! config=$(config_for "$demo"); then
  echo "unknown demo \"$demo\"; one of: $demos (or a .json file)" >&2
  exit 2
fi
if ! [[ "$frames" =~ ^[0-9]+$ ]] || ((frames < 1)); then
  echo "FRAMES must be 1 or more, got \"$frames\"" >&2
  exit 2
fi
find_rubblesim

# 1. Run it once and record it: the recording fixes the seed and every
#    command, so the frames come from exactly this run.
recording=$(mktemp "${TMPDIR:-/tmp}/rubblesim_demo.XXXXXX")
trap 'rm -f "$recording"' EXIT
run=(--scenario "$config" --headless --record "$recording")
[[ -n "${SEED:-}" ]] && run+=(--seed "$SEED")
if ! grep -q '"run_seconds"' "$config"; then
  run+=(--ticks "${TICKS:-720}")
fi
echo "==> Recording $config"
report=$("$bin" "${run[@]}")
grep -E "^(seed|path|settling|state hash) " <<<"$report" || true

# 2. Evenly spaced ticks, from 0 to the last.
ticks=$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1]))["ticks"])' "$recording")
export_args=()
last=-1
for ((i = 0; i < frames; i++)); do
  if ((frames == 1)); then
    tick=$ticks
  else
    tick=$((ticks * i / (frames - 1)))
  fi
  if ((tick != last)); then # a short run can't fill every frame
    export_args+=(--export-frame "$tick")
    last=$tick
  fi
done

# 3. Replay and export. The export checks itself and fails if anything is
#    wrong; "exported" names the folder.
echo "==> Exporting $((${#export_args[@]} / 2)) frames of $ticks ticks into $out/"
"$bin" --replay "$recording" "${export_args[@]}" --output "$out" |
  grep -E '^(frame |checked|exported)'
