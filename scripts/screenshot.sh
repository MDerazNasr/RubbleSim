#!/usr/bin/env bash
# Draw one frame without opening a window and save it as a demo picture.
#
# Usage: scripts/screenshot.sh [name]     writes docs/study/demos/<name>.png
# Build first with scripts/build.sh. Uses macOS's sips to convert to PNG.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
name="${1:-scene}"
mkdir -p docs/study/demos
image="$(mktemp -d)/frame.ppm"
trap 'rm -rf "$(dirname "$image")"' EXIT

./build/rubblesim --screenshot "$image"
sips -s format png "$image" --out "docs/study/demos/$name.png" >/dev/null
echo "Saved docs/study/demos/$name.png"
