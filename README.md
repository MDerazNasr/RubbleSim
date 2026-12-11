# RubbleSim

[![CI](https://github.com/MDerazNasr/RubbleSim/actions/workflows/ci.yml/badge.svg)](https://github.com/MDerazNasr/RubbleSim/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

A real-time C++20 simulation of a robot pushing through rubble: crates,
pipes, planks and everyday objects that slide, roll, jam and collapse.

![The robot clears a doorway, pushes everyday objects, topples a stack, jams pipes and planks, and the same run is shown in the debug view, as a floor map and as a replay](docs/media/rubblesim.gif)

## What it does

- **Physics:** its own collision engine (spatial-hash broadphase,
  sequential-impulse solver with friction, sleeping), plus MuJoCo for
  objects that roll and tip. Each scenario picks one.
- **Scenarios:** a blocked doorway, a stack collapse, a narrow path and a
  pipe-and-plank jam, each scored by how much of the path it clears.
- **Debug views:** contacts and normals, bounds, velocities, the contact
  graph, broadphase cells and a floor map, live or paused.
- **Deterministic replay:** a run is saved as its inputs (about 10 KB) and
  replays bit for bit, checked against state hashes; scrub back and forth.
- **Benchmarks:** per-frame simulation and render time, CSV output,
  p50/p95 summaries.
- **Sensor export:** camera image, depth, object-id mask, occupancy map,
  contact heatmap, poses and contacts, with camera intrinsics.

## Build and run

Needs a C++20 compiler, CMake 3.20+ and Python 3 with `jinja2`. CMake
downloads every library at a pinned version (GLFW, GLAD, GLM, Dear ImGui,
MuJoCo 4.1, nlohmann/json, stb, doctest). Videos also need `ffmpeg` and
Pillow.

~~~bash
git clone https://github.com/MDerazNasr/RubbleSim.git
cd RubbleSim
scripts/build.sh            # Debug build in build/: format check, build, every test
scripts/build.sh Release    # optimised build in build-release/
scripts/run_demo.sh --list              # the demos
scripts/run_demo.sh doorway             # blocked doorway (builds Release if needed)
scripts/run_demo.sh stack               # stack collapse (MuJoCo)
scripts/run_demo.sh narrow              # narrow path
scripts/run_demo.sh jam                 # pipe and plank jam (MuJoCo)
scripts/run_demo.sh objects             # everyday objects: drive them yourself
scripts/run_demo.sh room                # a different random room every run
scripts/run_demo.sh doorway --show debug   # with the debug overlays on
~~~

If your `python3` lacks `jinja2`, run
`RUBBLESIM_PYTHON=/path/to/python3 scripts/build.sh`.

**Keys:** W A S D or arrows drive (and take over a scripted drive) ·
Space pauses · N steps · R resets · 1–9 and 0 toggle overlays · P toggles
the pixel look · mouse orbits, pans and zooms · in a replay, Left/Right
step and Home/End jump.

## Replay, benchmarks and export

~~~bash
B=./build-release/rubblesim
$B --scenario configs/blocked_doorway.json --headless        # the run's report and state hash
$B --scenario configs/blocked_doorway.json --headless --record doorway.json
$B --replay doorway.json                                     # watch it, scrub the timeline
$B --replay doorway.json --headless                          # verify: exits 1 on a mismatch
$B --scenario configs/blocked_doorway.json --check-determinism --ticks 600
scripts/run_benchmark.sh                                  # every size, 3 runs; rewrites the tables
$B --scenario configs/bench_250.json --benchmark --csv bench_250.csv   # one run, drawn
$B --scenario configs/bench_250.json --benchmark --headless           # simulation only
scripts/results_tables.py measure                         # the scenario and export tables
scripts/export_demo_frames.sh doorway        # 10 frames into output/scenario_NNNN/
$B --replay doorway.json --export-frame 240  # one tick
$B --check-export output/scenario_0001       # check any export folder
scripts/make_video.sh doorway                # one demo as MP4 (output/videos/)
python3 scripts/make_demo_video.py           # the 74-second demo video
python3 scripts/make_readme_gif.py           # the GIF above
~~~

`$B --help` lists every option.

## Results

Apple M4 laptop, optimised build. Explained in
[docs/results.md](docs/results.md).

<!-- benchmark-table:start -->
| Objects | Simulation per step | Steps per second (headless) | Drawn frame p50 | p95 | max | Frames per second (drawn) | Draw calls |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 50 | 0.006 ms | 176,971 | 0.327 ms | 0.348 ms | 0.503 ms | 3,031 | 5 |
| 100 | 0.010 ms | 96,840 | 0.327 ms | 0.374 ms | 0.662 ms | 2,976 | 5 |
| 250 | 0.021 ms | 47,839 | 0.364 ms | 0.461 ms | 1.582 ms | 2,571 | 5 |
| 500 | 0.041 ms | 24,510 | 0.443 ms | 0.507 ms | 0.811 ms | 2,214 | 5 |

Median of 3 runs per cell; 1,200 frames per run after a warm-up; optimised build; CPU Apple M4 (10 cores), GPU Apple M4. Drawn frames are rendered offscreen at 1280 × 720 and wait for the GPU. Regenerate with `scripts/run_benchmark.sh` (raw frames land in `benchmarks/results/raw/`).
<!-- benchmark-table:end -->

<!-- results-scenarios:start -->
| Scenario | Engine | Objects (free + static) | Contact pairs (peak / at end) | Settling time | Path cleared | Sim cost per tick |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Blocked doorway | Box (ours) | 22 + 7 | 17 / 10 | 6.36 s | 100.0% | 4 µs |
| Stack collapse | MuJoCo | 18 + 5 | 19 / 10 | 4.78 s | n/a (no path) | 160 µs |
| Narrow path | Box (ours) | 15 + 7 | 17 / 13 | 4.24 s | 81.4% | 3 µs |
| Pipe and plank jam | MuJoCo | 21 + 7 | 35 / 30 | still moving at 18 s | 49.7% | 476 µs |

One scripted run of each scenario's own length, headless, optimised build. Every number but the cost is deterministic: 3 runs per scenario gave the same state hash, and the cost is their median. Regenerate with `scripts/results_tables.py measure`.
<!-- results-scenarios:end -->

## How it works

The core library holds the world and steps it at a fixed 1/120 s; it has
no window, so it runs headless and is unit tested. Drawing, the panel,
profiling, recording and export only read a snapshot after each step, so
none of them can change the result. Details:
[architecture](docs/architecture.md),
[collision system](docs/collision_system.md),
[replay system](docs/replay_system.md) and the
[technical report](docs/technical_report.md).

**Tests:** 577 unit tests plus end-to-end checks of the program, its
pictures, exports, scripts and documents. CI runs everything that needs
no GPU on Linux and macOS.

~~~bash
scripts/build.sh                                     # format check, build, all tests
ctest --test-dir build --output-on-failure           # the tests only
./build/tests/rubblesim_tests --test-case="*hash*"   # a subset of the unit tests
~~~

## Limitations

- Our engine has no rotation; scenes that need tipping use MuJoCo.
- Replays are exact on the same binary and machine, not across compilers
  or CPUs.
- The robot follows an open-loop script; there is no planner.
- The sensor is ideal: no noise or distortion.

The full list, with measurements and fixes:
[docs/limitations.md](docs/limitations.md).

## License

MIT ([LICENSE](LICENSE)). The room's furniture art is from the 2D!PIXX
tileset (CC BY 4.0, see [assets/CREDITS.md](assets/CREDITS.md)); the
libraries keep their own licenses.
