#!/usr/bin/env bash
# Draw one frame without opening a window and save it as a demo picture.
#
# Usage: scripts/screenshot.sh [name [yaw pitch distance [ticks]]]
# Set SCENARIO=configs/<file>.json to draw a scenario instead of the demo scene,
# and EXTRA="..." for more options, e.g. EXTRA="--panel --show grid".
# Writes docs/study/demos/<name>.png. Angles are in degrees, distance in metres.
# Build first with scripts/build.sh. Uses macOS's sips to convert to PNG.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
name="${1:-scene}"
mkdir -p docs/study/demos
image="$(mktemp -d)/frame.ppm"
trap 'rm -rf "$(dirname "$image")"' EXIT

# Optional: yaw pitch distance, then ticks.
args=()
if [[ $# -ge 4 ]]; then args+=(--view "$2" "$3" "$4"); fi
if [[ $# -ge 5 ]]; then args+=(--ticks "$5"); fi
# EXTRA is split into words on purpose.
# shellcheck disable=SC2086
./build/rubblesim ${SCENARIO:+--scenario "$SCENARIO"} ${EXTRA:-} \
  --screenshot "$image" ${args[@]+"${args[@]}"}
sips -s format png "$image" --out "docs/study/demos/$name.png" >/dev/null
echo "Saved docs/study/demos/$name.png"
