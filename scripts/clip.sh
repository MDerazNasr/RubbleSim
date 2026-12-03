#!/usr/bin/env bash
# Record a short looping GIF that circles the scene, without opening a window.
#
# Usage: scripts/clip.sh <name> [pitch distance]
# Writes docs/study/demos/<name>.gif. Build first with scripts/build.sh.
# Needs ffmpeg (brew install ffmpeg).
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
name="${1:?usage: scripts/clip.sh <name> [pitch distance]}"
pitch="${2:-27}"
distance="${3:-3.8}"
frames="$(mktemp -d)"
trap 'rm -rf "$frames"' EXIT
mkdir -p docs/study/demos

# One picture every 10 degrees: 36 frames at 12 per second is a 3 second loop.
for i in $(seq 0 35); do
  ./build/rubblesim --screenshot "$frames/$(printf %02d "$i").ppm" \
    "$((i * 10))" "$pitch" "$distance" >/dev/null
done

# A small picture, 32 shared colours and no dithering keep the file small.
ffmpeg -v error -y -framerate 12 -i "$frames/%02d.ppm" -filter_complex \
  "scale=480:-1,split[a][b];[a]palettegen=max_colors=32[p];[b][p]paletteuse=dither=none" \
  "docs/study/demos/$name.gif"
echo "Saved docs/study/demos/$name.gif"
