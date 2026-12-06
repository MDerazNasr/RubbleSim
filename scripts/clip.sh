#!/usr/bin/env bash
# Record a short looping GIF without opening a window.
#
# Usage:
#   scripts/clip.sh <name> [pitch distance]            circle the scene
#   scripts/clip.sh --sim <name> [yaw pitch distance]  run the simulation for 3 s
#                                                      from a fixed camera
# Set SCENARIO=configs/<file>.json to film a scenario instead of the demo scene,
# PANEL=1 to include the control panel and the object labels, and
# REPLAY=<recording>.json to film a recorded run (with --sim).
# Writes docs/study/demos/<name>.gif. Build first with scripts/build.sh.
# Needs ffmpeg (brew install ffmpeg).
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
mode=orbit
if [[ "${1:-}" == "--sim" ]]; then
  mode=sim
  shift
fi
name="${1:?usage: scripts/clip.sh [--sim] <name> [...]}"
frames="$(mktemp -d)"
trap 'rm -rf "$frames"' EXIT
mkdir -p docs/study/demos

# 36 frames at 12 per second: a 3 second loop.
for i in $(seq 0 35); do
  frame="$frames/$(printf %02d "$i").ppm"
  if [[ "$mode" == orbit ]]; then
    # One picture every 10 degrees around the scene.
    ./build/rubblesim ${SCENARIO:+--scenario "$SCENARIO"} ${PANEL:+--panel} \
      --screenshot "$frame" --view "$((i * 10))" "${2:-27}" "${3:-3.8}" >/dev/null
  else
    # 10 ticks (1/12 s) apart, so the clip plays at real speed.
    ./build/rubblesim ${SCENARIO:+--scenario "$SCENARIO"} ${REPLAY:+--replay "$REPLAY"} ${PANEL:+--panel} \
      --screenshot "$frame" --view "${2:-37}" "${3:-27}" "${4:-6}" --ticks "$((i * 10))" >/dev/null
  fi
done

# A small picture, 32 shared colours and no dithering keep the file small.
ffmpeg -v error -y -framerate 12 -i "$frames/%02d.ppm" -filter_complex \
  "scale=480:-1,split[a][b];[a]palettegen=max_colors=32[p];[b][p]paletteuse=dither=none" \
  "docs/study/demos/$name.gif"
echo "Saved docs/study/demos/$name.gif"
