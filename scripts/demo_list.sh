# The demo scenarios by short name (P10.2), shared by run_demo.sh and
# export_demo_frames.sh. Sourced, not run.

demos="doorway stack narrow jam objects room"

# Prints the scenario file for a demo name (or a .json path as given);
# fails for an unknown name.
config_for() {
  case "$1" in
    doorway) echo configs/blocked_doorway.json ;;
    stack) echo configs/stack_collapse.json ;;
    narrow) echo configs/narrow_path.json ;;
    jam) echo configs/pipe_plank_jam.json ;;
    objects) echo configs/everyday_objects.json ;;
    room) echo configs/random_room.json ;;
    *.json) echo "$1" ;;
    *) return 1 ;;
  esac
}

# Sets $bin: RUBBLESIM_BIN if given, otherwise the Release build (made or
# brought up to date first).
find_rubblesim() {
  if [[ -n "${RUBBLESIM_BIN:-}" ]]; then
    bin="$RUBBLESIM_BIN"
    return
  fi
  echo "==> Building the optimised version (build-release/)"
  local configure=(-S . -B build-release -DCMAKE_BUILD_TYPE=Release)
  if [[ -n "${RUBBLESIM_PYTHON:-}" ]]; then
    configure+=(-DRUBBLESIM_PYTHON_EXECUTABLE="$RUBBLESIM_PYTHON")
  fi
  cmake "${configure[@]}" >/dev/null
  cmake --build build-release --target rubblesim \
    -j "$(sysctl -n hw.ncpu 2>/dev/null || nproc)" >/dev/null
  bin=build-release/rubblesim
}
