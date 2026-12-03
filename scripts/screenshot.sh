#!/usr/bin/env bash
# Draw one frame without opening a window and save it for the dashboard.
#
# Usage: scripts/screenshot.sh [name]     writes .herdr/output/<name>.png
# Build first with scripts/build.sh. Uses macOS's sips to convert to PNG.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
name="${1:-scene}"
mkdir -p .herdr/output
image="$(mktemp -d)/frame.ppm"
trap 'rm -rf "$(dirname "$image")"' EXIT

./build/rubblesim --screenshot "$image"
sips -s format png "$image" --out ".herdr/output/$name.png" >/dev/null
echo "Saved .herdr/output/$name.png"
