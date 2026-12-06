#!/usr/bin/env bash
# Check formatting, configure, build and test RubbleSim.
#
# Usage:
#   scripts/build.sh            Debug build in build/
#   scripts/build.sh Release    Release build in build-release/ (for benchmarks)
#
# To choose the Python that GLAD uses (it needs jinja2), set RUBBLESIM_PYTHON:
#   RUBBLESIM_PYTHON=/path/to/python3 scripts/build.sh

# Stop at the first failing command (-e), treat unset variables as errors (-u),
# and fail a pipeline if any part of it fails (-o pipefail).
set -euo pipefail

build_type="${1:-Debug}"
case "$build_type" in
  Debug) build_dir="build" ;;
  Release) build_dir="build-release" ;;
  *)
    echo "usage: scripts/build.sh [Debug|Release]" >&2
    exit 2
    ;;
esac

# Run from the repository root, wherever the script was called from.
cd "$(dirname "${BASH_SOURCE[0]}")/.."

echo "==> Checking formatting"
if command -v clang-format >/dev/null; then
  if ! git ls-files --cached --others --exclude-standard '*.cpp' '*.h' | xargs clang-format --dry-run --Werror; then
    echo "Some files are not formatted. Fix them with:" >&2
    echo "  git ls-files --cached --others --exclude-standard '*.cpp' '*.h' | xargs clang-format -i" >&2
    exit 1
  fi
else
  echo "clang-format not found; skipping (install with: brew install clang-format)"
fi

echo "==> Configuring ($build_type, in $build_dir/)"
configure_args=(-S . -B "$build_dir" -DCMAKE_BUILD_TYPE="$build_type")
if [[ -n "${RUBBLESIM_PYTHON:-}" ]]; then
  configure_args+=(-DRUBBLESIM_PYTHON_EXECUTABLE="$RUBBLESIM_PYTHON")
fi
cmake "${configure_args[@]}"

echo "==> Building"
cmake --build "$build_dir" --parallel

echo "==> Testing"
ctest --test-dir "$build_dir" --output-on-failure
