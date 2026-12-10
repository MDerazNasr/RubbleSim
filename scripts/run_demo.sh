#!/usr/bin/env bash
# Run one of RubbleSim's demo scenarios (P10.2): builds the fast (Release)
# version if needed, then opens the window on the scenario.
#
# Usage:
#   scripts/run_demo.sh [demo] [rubblesim options...]
#   scripts/run_demo.sh --list
#
# Demos (default: doorway):
#   doorway   Blocked doorway: the robot clears rubble from a doorway
#   stack     Stack collapse: dominoes knock down two towers
#   narrow    Narrow path: clutter jams in a corridor
#   jam       Pipe and plank jam: long pieces wedge across a gap
#   objects   Everyday objects: balls, barrels, crates (drive it yourself)
#   room      Random room: a different room every run
# A path to any scenario file works too.
#
# Anything after the demo is passed to rubblesim, for example:
#   scripts/run_demo.sh doorway --show debug     the debugging view
#   scripts/run_demo.sh stack --expand-panel     the full control panel
#   scripts/run_demo.sh jam --headless           no window: the run's report
#   scripts/run_demo.sh doorway --record run.json, then
#   scripts/run_demo.sh --replay run.json        watch it again exactly
#
# Settings (environment variables):
#   RUBBLESIM_BIN=path   use this rubblesim instead of building Release
#   RUBBLESIM_PYTHON=... the Python the build uses (see scripts/build.sh)

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

source scripts/demo_list.sh

if [[ "${1:-}" == "--list" ]]; then
  for demo in $demos; do
    printf '%-8s %s\n' "$demo" "$(config_for "$demo")"
  done
  exit 0
fi

# The demo, unless the first word is already an option (--replay, say).
args=()
if [[ $# -eq 0 || "$1" != -* ]]; then
  demo="${1:-doorway}"
  [[ $# -gt 0 ]] && shift
  if ! config=$(config_for "$demo"); then
    echo "unknown demo \"$demo\"; one of: $demos (or a .json file)" >&2
    exit 2
  fi
  if [[ ! -f "$config" ]]; then
    echo "no such scenario file: $config" >&2
    exit 2
  fi
  args=(--scenario "$config")
fi

find_rubblesim
exec "$bin" ${args[@]+"${args[@]}"} "$@"
