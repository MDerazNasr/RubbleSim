#!/usr/bin/env bash
# Make an MP4 of a run (P10.3): rubblesim draws the replay offscreen as a
# picture sequence, then ffmpeg encodes it. Plays at real speed.
#
# Usage:
#   scripts/make_video.sh <demo or recording> [video.mp4] [rubblesim options...]
#
#   demo:       doorway, stack, narrow, jam, objects, room or a scenario
#               .json; it is run and recorded first, and the recording is
#               kept beside the video (video.replay.json)
#   recording:  a run saved with --record; the video replays it exactly
#   video.mp4:  default output/videos/<name>.mp4
#   options:    passed to rubblesim's --video, for example
#               --panel  --show debug  --view 30 35 7  --pixel 0
#
# Settings (environment variables):
#   FPS=30               pictures per second (must divide 120: 24, 30, 60)
#   TICKS=720            length for a demo without a scripted length
#   SEED=N               the seed, for "room"
#   CRF=20               H.264 quality: lower is better and bigger (18-28)
#   KEEP_FRAMES=1        keep the picture sequence (printed at the end)
#   RUBBLESIM_BIN=path   use this rubblesim instead of building Release
# Needs ffmpeg (brew install ffmpeg).

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
source scripts/demo_list.sh

input="${1:?usage: scripts/make_video.sh <demo or recording> [video.mp4] [options...]}"
shift
video=""
if [[ $# -gt 0 && "$1" != -* ]]; then
  video="$1"
  shift
fi
fps="${FPS:-30}"
crf="${CRF:-20}"

# What to film: a recording as it is, or a demo to record first.
recording=""
config=""
if [[ -f "$input" ]] && grep -q '"rubblesim-recording"' "$input"; then
  recording="$input"
  name="$(basename "$input" .json)"
elif config=$(config_for "$input"); then
  if [[ ! -f "$config" ]]; then
    echo "no such scenario file: $config" >&2
    exit 2
  fi
  name="$(basename "$config" .json)"
  [[ "$input" != *.json ]] && name="$input"
else
  echo "unknown demo or recording \"$input\"; one of: $demos," \
    "a scenario .json or a recording .json" >&2
  exit 2
fi
video="${video:-output/videos/$name.mp4}"
if [[ "$video" != *.mp4 ]]; then
  echo "the video's name must end in .mp4, got \"$video\"" >&2
  exit 2
fi
if ! [[ "$fps" =~ ^[0-9]+$ ]] || ((fps < 1 || 120 % fps != 0)); then
  echo "FPS must divide 120 evenly (24, 30, 60, ...), got \"$fps\"" >&2
  exit 2
fi
if ! command -v ffmpeg >/dev/null; then
  echo "ffmpeg not found (brew install ffmpeg)" >&2
  exit 2
fi
find_rubblesim
mkdir -p "$(dirname "$video")"

frames=$(mktemp -d "${TMPDIR:-/tmp}/rubblesim_video.XXXXXX")
if [[ -n "${KEEP_FRAMES:-}" ]]; then
  trap 'echo "pictures kept in $frames"' EXIT
else
  trap 'rm -rf "$frames"' EXIT
fi

# 1. A demo is recorded first, beside the video, so the video can be
#    remade or checked exactly.
if [[ -z "$recording" ]]; then
  recording="${video%.mp4}.replay.json"
  run=(--scenario "$config" --headless --record "$recording")
  [[ -n "${SEED:-}" ]] && run+=(--seed "$SEED")
  if ! grep -q '"run_seconds"' "$config"; then
    run+=(--ticks "${TICKS:-720}")
  fi
  echo "==> Recording $config"
  report=$("$bin" "${run[@]}")
  grep -E "^(seed|path|settling|state hash) " <<<"$report" || true
fi

# 2. Every picture, offscreen.
echo "==> Drawing $recording at $fps pictures per second"
"$bin" --replay "$recording" --video "$frames" --fps "$fps" "$@" |
  grep -E '^video '

# 3. Encode: H.264 in yuv420p so every player opens it; faststart puts the
#    index first so it plays while downloading. Width and height are even.
echo "==> Encoding $video"
ffmpeg -v error -y -framerate "$fps" -i "$frames/frame_%05d.png" \
  -c:v libx264 -preset medium -crf "$crf" -pix_fmt yuv420p \
  -movflags +faststart "$video"
size=$(du -k "$video" | cut -f1)
echo "==> Saved $video (${size} KB)"
