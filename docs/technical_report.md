# RubbleSim: technical report

<!-- Numbers wrapped in "n:NAME" comment markers are filled in from the
saved measurements by scripts/results_tables.py; the rest is written by
hand. -->

*A real-time C++ simulation and rendering sandbox for robot–debris
interaction, with custom broadphase collision, contact visualization,
deterministic replay, benchmark telemetry and synthetic map export.*

December 2026 · C++20, OpenGL 3.3, MuJoCo 4.1 · macOS (Apple M4)

## Abstract

RubbleSim simulates a robot blade clearing cluttered, unstable debris:
crates, rubble, pipes, planks, barrels and everyday objects. It shows what
the simulation is doing as it runs:

- contacts and their normals;
- the contact graph;
- the broadphase grid;
- a floor occupancy map;
- live timings.

It provides two physics engines behind one interface. One is a box engine
written for this project: a spatial-hash broadphase and a
sequential-impulse solver. The other is MuJoCo, for objects that must
roll and tip.

Every run is deterministic. A recording of the inputs, about 10 KB for a
7.5 s run, replays it bit for bit, verified against state hashes as it
plays. Any tick can be jumped to through in-memory keyframes.

From any replayed tick it exports the seven outputs a perception or
mapping pipeline needs: camera image, depth, object-id mask, occupancy
map, contact heatmap, object poses and contacts.

Measured on an Apple M4 laptop:

- 500 objects run at <!-- n:fps500 -->2,214<!-- /n --> drawn frames a second, with a p95 frame time of
  <!-- n:p95_500 -->0.507<!-- /n --> ms;
- the doorway scenario clears <!-- n:doorway_cleared -->100<!-- /n -->% of its blocked path;
- the project has 577 unit and integration test cases, plus 45 checks
  that run the program end to end.

## 1. Problem

Robots in disaster sites, warehouses and industrial plants meet messy
physical obstacles: piles that shift, stacks that fall, pieces that wedge
in a gap. Developing for those settings needs a simulator that is:

- **interactive:** fast enough to watch and drive in real time;
- **inspectable:** contacts, forces and state are visible, not hidden in
  a black box;
- **reproducible:** a bug seen once can be replayed exactly, and a change
  can be compared run against run;
- **measurable:** frame, simulation, collision and render cost are
  reported, not guessed;
- **useful downstream:** produces the images, maps and labels that
  perception and planning code consume.

RubbleSim is a small engine built to those five requirements. It does not
aim for physical accuracy (section 6).

## 2. System overview

![Nine moments from the demo video: the doorway push, the debug view, the floor map from above, the stack collapse, replay, the benchmark and the export](study/demos/p104-demo-video.png)

The code is a static library, `rubblesim_core`, with no window, plus a
thin program. The library holds:

- the simulation and the two physics engines;
- replay;
- the CPU side of rendering;
- profiling;
- export.

The program adds the window (GLFW), the control panel (Dear ImGui), input
and the run modes. The modes are: window, headless, screenshot, video,
benchmark, export and determinism check. Dependencies are fetched by
CMake, so one command builds everything.

Three choices shape the design:

1. **One copyable world state.** `WorldState` holds the tick, every
   object, the last command, the pusher and the last step's contacts.
   `World::step(command)` is the only way it changes. Snapshots, hashing,
   comparison and keyframes are therefore copies and reads of one struct.
2. **The presentation only reads.** Rendering, the panel, profiling,
   recording and export read a frozen `FrameSnapshot` after each step.
   The same run gives the same state hash whether it runs headless, in a
   window, into a video or under the profiler.
3. **A fixed timestep and input sources.** A fixed-step clock turns real
   time into whole 1/120 s steps, at most 8 per frame. Each step's command
   comes from an `InputSource`: the keyboard, a scenario's script, a
   person taking the script over, or a recording. That one seam makes
   replay, scripted demos and benchmarks reuse the same loop.

Full detail: [architecture.md](architecture.md).

## 3. What was built

### 3.1 Collision and physics: our box engine

Each step:

1. A **spatial hash** finds candidate pairs. Each object's bounds are
   listed in uniform cells; the `(cell key, id)` entries are **sorted**
   instead of hashed, so pairs come out in the same order every run.
   Objects covering more than 64 cells (the floor, long walls) are checked
   directly.
2. **AABB contacts** are made: normal along the axis of least overlap,
   penetration, point and relative velocity.
3. A **sequential-impulse solver** runs 8 passes per step with Coulomb
   friction and warm starting. Restitution applies above 1 m/s.
4. **Position correction** removes 40% of the overlap beyond a 5 mm slop
   each step.
5. Objects **sleep** after 0.5 s under 5 cm/s.
6. A **support rule** slides boxes off edges they overhang.

The blade is kinematic; its velocity is clipped so it slides along walls
instead of crushing through them.

The grid is **tested against a brute-force reference**. Its output must be
identical, the same pairs in the same order, on 400 seeded scenes × 4
cell sizes and step by step in driven scenes. It is 47× faster than brute
force at 4,000 objects.

### 3.2 MuJoCo behind the same interface

The box engine can't rotate objects, so towers drop instead of falling
over. Rather than grow it into a full rigid-body engine, MuJoCo was added
behind `PhysicsBackend`; each scenario picks an engine.

- The MuJoCo model is built in code from the world state, converting
  y-up to z-up and full sizes to half sizes.
- The blade is a 500 kg body driven by force-limited motors.
- Each 120 Hz tick runs 4 MuJoCo steps; one step per tick threw objects
  over the walls in 18 of 90 random drives.
- MuJoCo's contacts are reported one per pair per tick, as impulses, so
  every debug view and metric works on either engine.

![The same knocked tower: on our engine the crates drop straight down and still stand two and three high (left); on MuJoCo they tumble to the floor (right)](study/demos/P4.11-stack-box.png)
![MuJoCo after the same push: every crate tumbled to the floor](study/demos/P4.11-stack-mujoco.png)

Full detail: [collision_system.md](collision_system.md).

### 3.3 Debug visualization

Ten overlays read the frame snapshot:

- bounds coloured by state (awake, asleep, static, pusher);
- contact points with normal arrows (length ∝ √impulse);
- the contact graph (union-find groups);
- velocity arrows;
- trails;
- the broadphase's occupied cells;
- object ids;
- axes;
- the occupancy map;
- the sensor's frustum.

The panel shows a contact list, the floor map over time, frame-time
graphs, the per-section timing and the scenario's metrics.

### 3.4 Deterministic replay

- **State hash.** FNV-1a over the exact bits of the changing state.
- **Recording.** The embedded scenario and catalogue, the seed, engine,
  timestep and build kind, run-length-encoded commands (900 ticks → 8
  entries), and a checkpoint hash every 60 ticks.
- **Playback.** Just another input source. A headless replay exits with
  1 on the first checkpoint mismatch.
- **Seeking.** Keyframes are whole `World` copies every 120 ticks. A
  `WorldState` copy alone was measured not to continue bit for bit on
  MuJoCo, whose solver keeps state of its own. Any jump re-simulates at
  most 119 ticks.

Full detail: [replay_system.md](replay_system.md).

### 3.5 Synthetic sensor and map export

An offscreen sensor camera renders three passes:

- colour;
- linear depth in millimetres (16-bit PNG);
- object ids (an integer target, id + 1, 0 for nothing).

The floor occupancy map and the contact heatmap are 10 cm grids. Poses and
contacts are JSON. An export run writes the scope's folder layout:

- `frames/<kind>/frame_<tick>.*`;
- `metadata.json` with camera intrinsics and conventions;
- the replay;
- the benchmark CSV;
- per-file costs.

The export then **checks itself** the way a reader would. A re-export from
the export's own replay must be byte-identical.

![One export: camera, depth, object ids, floor map and contact heat at four ticks of the doorway run](study/demos/p102-export-demo-frames.png)

### 3.6 Profiling and benchmarks

Every frame is split into simulation, broadphase, contacts and render,
with counts of candidate pairs, contacts, awake objects and draw calls.
`--benchmark` runs a scene for a fixed number of ticks, drawn offscreen or
simulation only. It writes every frame to CSV and a summary with
p50/p95/max. `run_benchmark.sh` runs four sizes three times each and
regenerates the README's table.

## 4. How it was measured

| What | Method |
| --- | --- |
| Machine | Apple M4 laptop (10 CPU cores, integrated GPU), macOS, plugged in, other apps closed. A busy machine measured twice as slow, so this matters |
| Build | Optimised (Release). The debug build is used for tests only |
| Frames | 1,200 measured frames per run after 120 warm-up frames. Drawn frames are rendered offscreen at 1280 × 720 and timed until the GPU finishes (`glFinish`), so GPU work is counted, not just queued |
| Repeats | 3 runs per configuration; tables show the median of the runs, so one unlucky run doesn't move a cell |
| Scenario metrics | One scripted run per scenario. They are deterministic: 3 runs gave identical state hashes, and only the cost per tick is a median |
| Settling | From the first motion until nothing but the robot has moved faster than 5 cm/s for 0.5 s. The same rule is used on both engines, rather than each engine's own sleep flag, so they compare |
| Path cleared | The share of the path's floor cells blocked at the start that are free at the end, on a 10 cm grid |
| Export cost | Per file, timed from the start of encoding to the file written; medians over 10 frames |
| Numbers in documents | Generated from saved CSVs; tests fail if a table and its data disagree |

## 5. Results

Full tables and their discussion: [results.md](results.md).

**Scenarios.**

- The **blocked doorway** clears <!-- n:doorway_cleared -->100<!-- /n -->% of its blocked path and settles <!-- n:doorway_settle -->6.36<!-- /n --> s
  after the first push.
- The **narrow path** clears <!-- n:narrow_cleared -->81.4<!-- /n -->%, then the pieces jam between the walls.
- The **pipe and plank jam** clears <!-- n:jam_cleared -->49.7<!-- /n -->%. That is by design: the gap is
  narrower than the pieces. Widening only the gap clears 97.7%.
- The **stack collapse** (MuJoCo) brings a tower down and settles <!-- n:stack_settle -->4.78<!-- /n --> s
  after the hit.

**Performance.** At 500 objects a drawn frame takes <!-- n:p50_500 -->0.443<!-- /n --> ms at the median
and <!-- n:p95_500 -->0.507<!-- /n --> ms at p95: <!-- n:fps500 -->2,214<!-- /n --> frames a second. The simulation is <!-- n:sim_500 -->0.039<!-- /n --> ms of
that and the rest is drawing. Simulation cost grows roughly linearly,
because the spatial hash keeps pair checks proportional to the objects.

**The profiling story.** The first benchmark showed drawing was 96% of a
frame and grew with the object count. A sampling profiler put the time in
one `glDrawElements` call per object, plus per-object uniform uploads.
Instanced batching by mesh and texture cut 509 draw calls to 5 and the
500-object frame from 1.055 ms to 0.443 ms (2.4× faster), with
byte-identical pictures.

![Typical drawn frame before and after instanced batching](study/demos/P8.6-instancing.png)

**Engines.** Our engine costs <!-- n:box_cost -->3–4<!-- /n --> µs a tick on its scenarios; MuJoCo
costs <!-- n:mujoco_cost -->160–476<!-- /n --> µs on its heavier ones. Both are far inside the 8,333 µs a
120 Hz tick allows. On the same knocked tower the box engine leaves a
2.4 m pile and MuJoCo leaves one crate (0.6 m).

**Exports.** All seven outputs of one frame take about 20 ms and
115 KB. PNG encoding of the RGB image is the largest single cost.

## 6. What is simplified

The scope asked for physics that is "simple but honest". Each of these is
measured in [limitations.md](limitations.md):

- **Box engine:** no rotation; every shape collides as its axis-aligned
  box; one contact point per pair; stacks heavier on top go soft beyond
  about 10:1; tipping is faked by sliding.
- **MuJoCo:** contacts don't bounce; settling is slower and varies (a
  rolling pipe took 25 s in one run).
- **Determinism:** exact only for the same binary on the same machine.
  Debug and optimised builds diverge: one doorway run settled in 4.9 s in
  one and 21 s in the other.
- **Robot:** a kinematic blade on an open-loop script; no planner, so it
  can't recover from a jam.
- **Sensor:** ideal, with no noise, distortion or blur.
- **Out of scope by design:** deformables, fracture, fluids, SLAM,
  planning, ROS 2 and learning.

## 7. Engineering process

- **Tests.**
  - 577 doctest cases cover the core: maths, broadphase, contacts,
    solver, sleep, both engines, replay, export and the metrics.
  - 45 CTest checks run the program end to end (one of them is the
    577 cases): screenshots with pixel
    checks, determinism across two processes, replay verification, export
    self-checks, scripts, video, and these documents' numbers and links.
- **Planted bugs.** Each task's tests were proven by deliberately breaking
  the code and confirming a test fails. Some plants exposed weak tests, and those were fixed.
  Examples: a plant that moved only one of two blocks; a case-insensitive
  file check.
- **Differential testing.** The spatial hash against brute force; the two
  engines against each other on the same scenes; scrubbing against
  straight playback; export against re-export.
- **Gates.** Every task builds with `-Wall -Wextra` and no warnings,
  passes the clang-format check and the full test suite before it is
  committed.
- **Decisions.** 108 design decisions are recorded with the alternatives
  considered and why one was chosen.

## 8. Lessons learned

1. **Determinism is a design property, not a feature.** It came almost
   free because state was in one struct, pairs were sorted and time was
   fixed from the start. MuJoCo's hidden solver state was the one leak,
   caught by a test comparing a restored keyframe with straight play.
2. **Measure before optimising.** The guess would have been physics; the
   profile said draw calls. One change (instancing) gave 2.4×.
3. **A simple engine beside a real one is a good teacher.** Comparing them
   with identical metric definitions turned "it looks wrong" into "the
   pile ends 2.4 m against 0.6 m high, because nothing can rotate".
4. **Chaos is real.** Shifting one scripted step by one tick can wedge a
   pipe. An open-loop script on a contact-rich pile is fragile, and that
   is the argument for a closed-loop robot.

## 9. Future work

1. A closed-loop robot that plans from the exported occupancy map and
   detects a jam.
2. Oriented boxes and rotation in the box engine.
3. Sensor noise models, so exports can train perception.
4. A ROS 2 bridge for the images and the map.
5. Cross-platform determinism checks in CI.

## Reproduce

```bash
scripts/build.sh                         # build and run every test
scripts/run_demo.sh doorway              # watch a scenario
scripts/run_benchmark.sh                 # Table 2 (about 15 seconds)
scripts/results_tables.py measure        # Tables 1 and 3 (under a minute)
scripts/export_demo_frames.sh doorway    # a sensor export
python3 scripts/make_demo_video.py       # the 74-second demo video
```
