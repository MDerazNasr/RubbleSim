# RubbleSim

> A real-time C++ simulation and rendering sandbox for robot–debris
> interaction, with custom broadphase collision, contact visualization,
> deterministic replay, benchmark telemetry and synthetic map export.

[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)](#build)
[![OpenGL 3.3](https://img.shields.io/badge/OpenGL-3.3-5586A4)](#rendering-and-debug-views)
[![Physics: our engine + MuJoCo](https://img.shields.io/badge/physics-ours%20%2B%20MuJoCo-orange)](#simulation-and-collision)
[![CI](https://github.com/MDerazNasr/RubbleSim/actions/workflows/ci.yml/badge.svg)](https://github.com/MDerazNasr/RubbleSim/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

![A robot blade clears a blocked doorway; white crosses are contacts, lines join touching objects](docs/media/rubblesim.gif)

A robot blade pushes through piles of crates, rubble, pipes and planks.
RubbleSim simulates the contacts, shows them as they happen, records the
run so it replays bit for bit, measures what every part costs, and exports
the camera images, depth, object masks and floor maps a robot's software
would use.

**Watch:** the 74-second demo video is made with one command,
`python3 scripts/make_demo_video.py` ([how](#demo-video)).
**Read:** the [technical report](docs/technical_report.md) explains the
whole project in about fifteen minutes.

## Why robot–debris simulation?

Robots in disaster sites, warehouses and factories meet clutter that
shifts, jams, collapses and blocks their way. Developing for that needs a
simulator that is:

- **interactive:** fast enough to drive and watch live;
- **inspectable:** contacts, forces and state are visible;
- **reproducible:** a run seen once can be replayed exactly;
- **measurable:** every part's cost is reported, not guessed;
- **useful downstream:** it produces the images and maps perception and
  planning code consume.

RubbleSim is a small engine built around those five needs. It keeps the
physics simple and says so ([limitations](#limitations)).

## Features

- **Two physics engines behind one interface.** Our own box engine (a
  spatial-hash broadphase, sequential impulses with friction, warm
  starting, sleeping) and MuJoCo for objects that roll and tip. Each
  scenario picks one.
- **Four scored scenarios:** blocked doorway, stack collapse, narrow path,
  and a pipe-and-plank jam. Also everyday objects and a random room.
- **Ten debug overlays:** bounds, contacts and normals, the contact graph,
  velocities, trails, broadphase cells, ids, axes, the floor map and the
  sensor's view cone.
- **Deterministic replay.** Recordings of about 10 KB are checked against
  state hashes as they play; a timeline scrubs backwards and forwards.
- **Telemetry and benchmarks.** Per-frame simulation, broadphase, contact
  and render time; CSV output; p50/p95/max summaries.
- **Synthetic sensor and map export:** camera image, depth, object-id
  mask, occupancy map, contact heatmap, poses and contacts, with metadata.
  The export checks itself.
- **Video.** Any run or recording can be filmed frame-exact to MP4.
- **577 unit and integration tests**, plus end-to-end checks of the
  program, its pictures, exports, scripts and these documents.

## Architecture

```mermaid
flowchart LR
  scenario["Scenario JSON<br/>+ seed"] --> world
  input["Input source<br/>keyboard · script · replay"] -->|command per tick| world
  subgraph core["rubblesim_core (no window)"]
    world["World::step<br/>fixed 1/120 s"] --> backend["PhysicsBackend<br/>box engine · MuJoCo"]
    backend --> world
    world --> snapshot["FrameSnapshot<br/>(read-only)"]
  end
  snapshot --> renderer["Renderer<br/>+ debug overlays"]
  snapshot --> profiler["Profiler<br/>CSV, p50/p95"]
  snapshot --> recorder["Recorder<br/>replay JSON"]
  snapshot --> exporter["Exporter<br/>images, maps, JSON"]
```

The rule that holds it together: **the simulation never reads anything the
presentation writes.** Drawing, the panel, profiling, recording and export
only read a frozen snapshot after each step. The same run gives the same
state hash headless, in a window, under the profiler or into a video.

Each frame, a fixed-step clock turns real time into whole 1/120 s steps.
An input source gives each step's command, and the world steps. The
snapshot is then drawn in a few instanced batches with the overlays that
are on.

In depth: [architecture](docs/architecture.md),
[collision system](docs/collision_system.md) and
[replay system](docs/replay_system.md); the whole project in one document:
[technical report](docs/technical_report.md).

## Simulation and collision

![A domino run knocks a tower over on MuJoCo; lines join the touching crates](docs/media/stack.png)

**The world** holds every object's shape (box, cylinder, sphere, capsule),
pose, velocity, mass, friction and sleep state in one copyable struct.
`World::step(command)` is the only way it changes.

**Our box engine**, each step:

1. A spatial hash lists each object in uniform cells. The `(cell, id)`
   entries are sorted, not hashed, so candidate pairs come out in the same
   order every run. It is 47× faster than brute force at 4,000 objects,
   and tested to give identical pairs.
2. Overlapping boxes make contacts: normal along the axis of least
   overlap, depth, point and relative velocity.
3. A sequential-impulse solver runs 8 passes with friction, warm-started
   from the last step.
4. Position correction removes overlap beyond 5 mm.
5. Objects slower than 5 cm/s for half a second sleep.

**MuJoCo** replaces it for scenes that need rotation and real shapes, so
towers tip and pipes roll. The model is built in code from the same world
state, and its contacts are reported in the same form. Every view, metric
and export works on either engine.

**The robot** is a blade driven by commands: the keyboard, a scenario's
script, or a recording. On our engine it is kinematic and slides along
walls. On MuJoCo it is a 500 kg body pushed by force-limited motors.

## Rendering and debug views

![The debug view: boxes coloured by state, contact crosses, the contact graph, velocity arrows, ids, and the contact list in the panel](docs/media/debug.png)

- OpenGL 3.3 with instanced batches: 500 objects in 5 draw calls.
- A retro pixel-art look (press P to switch it off).
- An orbit camera with per-scenario presets.
- A Dear ImGui control panel: tick and state hash, pause/step/reset,
  contact list, floor map before and now, frame timings, the scenario's
  metrics and overlay toggles.
- Overlays draw from the same snapshot as the scene. Keys 1–9 and 0
  toggle them; `--show debug` turns the debug set on from the start.

![From above with the floor map: green cells were blocked by rubble and are now clear; the panel compares start and now](docs/media/occupancy.png)

## Deterministic replay

![A replay paused at tick 420: the timeline, the jump buttons, and 15 of 15 checkpoints matching](docs/media/replay.png)

- **What is saved:** a recording keeps the run's inputs, not its states:
  - the embedded scenario;
  - the seed;
  - the engine;
  - the commands, run-length encoded (900 ticks become 8 entries);
  - a state hash every 60 ticks.
- **Playback:** a replay is just another input source.
- **Checking:** the player compares hashes as it goes. A headless replay
  exits with 1 at the first mismatch.
- **Jumping:** keyframes (whole world copies every second) let the
  timeline jump to any tick, backwards too, by re-simulating at most 119
  ticks.

The guarantee is the same binary on the same machine: identical inputs
give identical bits. It is tested on every scenario, in one process and
across two.

## Benchmark mode

`--benchmark` runs a scenario for a fixed number of ticks, drawn offscreen
(waiting for the GPU each frame) or simulation only. It writes every frame
to CSV and prints p50/p95/max. `scripts/run_benchmark.sh` runs the four
benchmark scenes (50 to 500 objects of one rubble field) three times each
and regenerates this table:

<!-- benchmark-table:start -->
| Objects | Simulation per step | Steps per second (headless) | Drawn frame p50 | p95 | max | Frames per second (drawn) | Draw calls |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 50 | 0.006 ms | 176,971 | 0.327 ms | 0.348 ms | 0.503 ms | 3,031 | 5 |
| 100 | 0.010 ms | 96,840 | 0.327 ms | 0.374 ms | 0.662 ms | 2,976 | 5 |
| 250 | 0.021 ms | 47,839 | 0.364 ms | 0.461 ms | 1.582 ms | 2,571 | 5 |
| 500 | 0.041 ms | 24,510 | 0.443 ms | 0.507 ms | 0.811 ms | 2,214 | 5 |

Median of 3 runs per cell; 1,200 frames per run after a warm-up; optimised build; CPU Apple M4 (10 cores), GPU Apple M4. Drawn frames are rendered offscreen at 1280 × 720 and wait for the GPU. Regenerate with `scripts/run_benchmark.sh` (raw frames land in `benchmarks/results/raw/`).
<!-- benchmark-table:end -->

Batching objects by mesh and texture into instanced draws cut 509 draw
calls to 5 and the 500-object frame from 1.06 ms to 0.44 ms, with
byte-identical pictures ([before](benchmarks/before-instancing.csv)).

![The 500-object benchmark scene](docs/media/benchmark.png)

## Sensor and map export

![One export at four ticks: camera, depth, object ids, floor map and contact heat](docs/media/exports.png)

`--export-frame N` (or `scripts/export_demo_frames.sh`) saves every output
of chosen ticks from a replay:

~~~text
output/scenario_0001/
├── metadata.json        scenario, seed, camera intrinsics, conventions, file list
├── replay.json          the recording these frames came from
├── benchmark.csv        per-frame timings of the run
├── export_stats.csv     what each file cost: time and size
└── frames/
    ├── rgb/             640 × 480 camera image (PNG)
    ├── depth/           millimetres along the optical axis (16-bit PNG)
    ├── object_id/       object id + 1 per pixel, 0 = nothing (16-bit PNG)
    ├── occupancy/       10 cm floor grid: free, occupied, robot, cleared
    ├── contact_heatmap/ where contacts pushed, on the same grid
    ├── poses/           every object's position, rotation and velocity (JSON)
    └── contacts/        the tick's contacts: pair, point, normal, impulse (JSON)
~~~

After writing, the export checks itself the way a reader would:

- every file is present and readable;
- the ids in the masks match the poses;
- the metadata lists what is there.

`--check-export DIR` runs the same check on any folder.

## Results

The scope's three tables, generated from saved measurements by
`scripts/results_tables.py` (Apple M4 laptop, optimised build). The
[results document](docs/results.md) explains what each one shows.

### Scenarios

<!-- results-scenarios:start -->
| Scenario | Engine | Objects (free + static) | Contact pairs (peak / at end) | Settling time | Path cleared | Sim cost per tick |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Blocked doorway | Box (ours) | 22 + 7 | 17 / 10 | 6.36 s | 100.0% | 4 µs |
| Stack collapse | MuJoCo | 18 + 5 | 19 / 10 | 4.78 s | n/a (no path) | 160 µs |
| Narrow path | Box (ours) | 15 + 7 | 17 / 13 | 4.24 s | 81.4% | 3 µs |
| Pipe and plank jam | MuJoCo | 21 + 7 | 35 / 30 | still moving at 18 s | 49.7% | 476 µs |

One scripted run of each scenario's own length, headless, optimised build. Every number but the cost is deterministic: 3 runs per scenario gave the same state hash, and the cost is their median. Regenerate with `scripts/results_tables.py measure`.
<!-- results-scenarios:end -->

### Performance

<!-- results-performance:start -->
| Objects | FPS avg | Frame p50 | Frame p95 | Sim ms | Broadphase ms | Render ms |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 50 | 3,031 | 0.327 ms | 0.348 ms | 0.006 | 0.003 | 0.324 |
| 100 | 2,976 | 0.327 ms | 0.374 ms | 0.011 | 0.005 | 0.325 |
| 250 | 2,571 | 0.364 ms | 0.461 ms | 0.022 | 0.013 | 0.367 |
| 500 | 2,214 | 0.443 ms | 0.507 ms | 0.039 | 0.026 | 0.413 |

Drawn runs (offscreen, 1280 × 720, waiting for the GPU): median of 3 runs, 1,200 frames each, optimised build, Apple M4 (10 cores), GPU Apple M4. Same source as the README's table: `benchmarks/results/summary.csv`, from `scripts/run_benchmark.sh`.
<!-- results-performance:end -->

### Exports

<!-- results-exports:start -->
| Output | Resolution / grid size | Export time (per frame) | File size (per frame) |
| --- | --- | ---: | ---: |
| Sensor render (shared by the three images) | 640 × 480 (three passes) | 2.98 ms | no file |
| RGB | 640 × 480, 8-bit RGB | 7.56 ms | 48.8 KB |
| Depth | 640 × 480, 16-bit mm | 4.25 ms | 18.6 KB |
| Object ID mask | 640 × 480, 16-bit ids | 4.59 ms | 9.1 KB |
| Occupancy map | 100 × 100 cells of 0.10 m | 0.31 ms | 866 B |
| Contact heatmap | 100 × 100 cells of 0.10 m | 0.31 ms | 1.3 KB |
| Pose JSON | 30 objects | 0.36 ms | 29.4 KB |
| Contacts JSON | contacts of that tick | 0.11 ms | 5.9 KB |
| Replay JSON | 900 ticks | copied once per export | 10.1 KB (once per export) |

The blocked doorway's `scripts/export_demo_frames.sh` run: 10 frames, medians over the frames, optimised build. Times include encoding and writing the file; the sensor render is the three GPU passes and reading them back. From `benchmarks/results/exports.csv`.
<!-- results-exports:end -->

## Build

**Needs:**

- a C++20 compiler (Apple Clang 15+, GCC 11+ or Clang 14+);
- CMake 3.20+;
- Git;
- Python 3 with `jinja2` (`python3 -m pip install jinja2`), which GLAD
  uses to generate the OpenGL loader;
- an internet connection for the first configure.

Every library is downloaded and built by CMake at a pinned version: GLFW
3.4, GLAD 2.0.8, GLM 1.0.3, Dear ImGui 1.91.9, MuJoCo 4.1.0, nlohmann/json
3.11.3, stb and doctest 2.5.3.

**Optional:**

- `clang-format` for the format check;
- `ffmpeg` for videos;
- Pillow (`python3 -m pip install pillow`) for the demo video.

~~~bash
git clone https://github.com/MDerazNasr/RubbleSim.git
cd RubbleSim
scripts/build.sh            # Debug build in build/: format check, build, every test
scripts/build.sh Release    # optimised build in build-release/
~~~

If your `python3` lacks `jinja2`, point the build at one that has it:
`RUBBLESIM_PYTHON=/path/to/python3 scripts/build.sh`. The first configure
downloads and builds MuJoCo, which takes a few minutes.

## Run

### Demo scenarios

~~~bash
scripts/run_demo.sh --list              # the demos
scripts/run_demo.sh doorway             # blocked doorway (builds Release if needed)
scripts/run_demo.sh stack               # stack collapse (MuJoCo)
scripts/run_demo.sh narrow              # narrow path
scripts/run_demo.sh jam                 # pipe and plank jam (MuJoCo)
scripts/run_demo.sh objects             # everyday objects: drive them yourself
scripts/run_demo.sh room                # a different random room every run
scripts/run_demo.sh doorway --show debug   # with the debug overlays on
~~~

Scripted scenarios drive themselves; press any drive key to take over.
`run_demo.sh doorway` is a shortcut for
`./build-release/rubblesim --scenario configs/blocked_doorway.json`.

### Keys

| Key | Action |
| --- | --- |
| W A S D or arrows | Drive the blade (and take over a scripted drive) |
| Space | Pause / run |
| N | One step while paused |
| R | Reset the scenario |
| 1–9, 0 | Overlays: bounds, contacts, graph, velocity, trails, grid cells, ids, axes, floor map, sensor |
| P | Pixel look on or off |
| Left / Right | In a replay: one tick back or forward (Shift: one second) |
| Home / End | In a replay: the start or the end |
| Mouse | Left drag orbits, right drag pans, scroll zooms |

### Headless runs, recording and replay

~~~bash
B=./build-release/rubblesim
$B --scenario configs/blocked_doorway.json --headless        # the run's report and state hash
$B --scenario configs/blocked_doorway.json --headless --record doorway.json
$B --replay doorway.json                                     # watch it, scrub the timeline
$B --replay doorway.json --headless                          # verify: exits 1 on a mismatch
$B --scenario configs/blocked_doorway.json --check-determinism --ticks 600
~~~

### Benchmarks

~~~bash
scripts/run_benchmark.sh                                  # every size, 3 runs; rewrites the table above
$B --scenario configs/bench_250.json --benchmark --csv bench_250.csv   # one run, drawn
$B --scenario configs/bench_250.json --benchmark --headless           # simulation only
scripts/results_tables.py measure                         # the scenario and export tables
~~~

Re-measuring rewrites every table and the numbers the technical report
quotes. The explanations around them are written by hand for the
committed measurements, so read them as describing those.

### Exports and video

~~~bash
scripts/export_demo_frames.sh doorway        # 10 frames into output/scenario_NNNN/
$B --replay doorway.json --export-frame 240  # one tick
$B --check-export output/scenario_0001       # check any export folder
scripts/make_video.sh doorway                # one demo as MP4 (output/videos/)
python3 scripts/make_demo_video.py           # the full demo video
~~~

`$B --help` lists every option.

### Demo video

`scripts/make_demo_video.py` records the runs, films each shot with
`--video` from the recordings, adds captions and joins the shots into
`output/videos/rubblesim_demo.mp4`: 74 seconds, silent. Every shot is the
real simulation drawn from a saved run, and the recordings are kept beside
the video. `QUICK=1` makes a fast rough cut.

## Tests

~~~bash
scripts/build.sh                                     # format check, build, all tests
ctest --test-dir build --output-on-failure           # the tests only
./build/tests/rubblesim_tests --test-case="*hash*"   # a subset of the unit tests
~~~

- **Unit tests:** 577 doctest cases on the core library, with no window
  needed. They cover maths, broadphase, contacts, solver, sleep, both
  engines, replay, export and metrics.
- **End-to-end checks** run the program itself:
  - screenshots with pixel checks;
  - determinism across two processes;
  - replay verification;
  - export self-checks;
  - the scripts and the videos;
  - the documents' links and numbers.
- **The spatial hash** is tested against a brute-force reference on 400
  seeded scenes.
- **CI** ([GitHub Actions](.github/workflows/ci.yml)) builds on Linux and
  macOS and runs every check that needs no GPU. The drawing checks and
  the format check run locally with `scripts/build.sh`.

## Limitations

The physics is simple on purpose and measured where it falls short. The
full list, with numbers and fixes, is in
[docs/limitations.md](docs/limitations.md).

- **Our engine has no rotation** and collides every shape as its
  axis-aligned box. A knocked tower drops straight down (2.4 m high
  afterwards, against one crate high on MuJoCo). Scenes that need
  rotation use MuJoCo.
- **MuJoCo contacts don't bounce,** and rolling objects take longer to
  settle.
- **Determinism holds for the same binary on the same machine,** not
  across compilers, CPUs or debug and optimised builds.
- **The robot is a blade on an open-loop script.** There is no planner,
  so it can't recover from a jam.
- **The sensor is ideal** (no noise, distortion or blur), and the look is
  retro, not photorealistic.
- **All measurements are from one Apple M4 laptop.**
- **Out of scope:** deformables, fracture, fluids, SLAM, planning, ROS 2
  and machine learning.

## Future improvements

1. A closed-loop robot that plans from the exported floor map and backs
   off when it jams.
2. Oriented boxes and rotation in our own engine.
3. Sensor noise models (depth noise, dropouts, blur) for training
   perception.
4. A ROS 2 bridge publishing the images and the map.
5. Determinism checks on Linux and macOS in CI.

## Documents

| Document | Contents |
| --- | --- |
| [Technical report](docs/technical_report.md) | The whole project: problem, design, method, results, limits, process |
| [Architecture](docs/architecture.md) | Modules, data flow, the frame loop, determinism rules |
| [Collision system](docs/collision_system.md) | Broadphase, contacts, solver, sleep, MuJoCo |
| [Replay system](docs/replay_system.md) | State hash, recording format, verification, keyframes, seeking |
| [Results](docs/results.md) | The three measured tables and what they show |
| [Limitations](docs/limitations.md) | Every simplification, measured, with a fix |
| [Plan](docs/PLAN.md) | How it was built, phase by phase |
| [Build log](docs/study/build-log.md) | Every task with a demo picture |
| [Project scope](./RubbleSim%20Project%20Scope.pdf) | The original 29-page brief |

## License

RubbleSim's code and its own textures are under the [MIT license](LICENSE).

- **Third-party art** keeps its own license. The room's furniture is cut
  from the 2D!PIXX indoor tileset by Jana Ochse, under CC BY 4.0. See
  [assets/CREDITS.md](assets/CREDITS.md).
- **Libraries** are downloaded at build time and keep their own licenses:
  - MuJoCo: Apache 2.0;
  - GLFW: zlib;
  - Dear ImGui, GLM, nlohmann/json and doctest: MIT;
  - stb: MIT or public domain;
  - GLAD's generated loader: (WTFPL or CC0) and Apache 2.0.
