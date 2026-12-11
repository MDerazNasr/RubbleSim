# RubbleSim study guide

Everything you need to explain RubbleSim in an interview, at a high and a low
level: code, theory, concepts and design choices. It is written while the
project is built, task by task, and studied **after** the project is done.

## What's here

| Folder or file | What it is | Use it to |
| --- | --- | --- |
| [concepts/](concepts/concepts-index.md) | The ideas from first principles (build systems, transforms, …) | Learn the theory before the code |
| [lessons/](lessons/) | One lesson per task: what was built, why, how it works, how it was tested | Walk through the code |
| [quizzes/](quizzes/) | Every question per phase, with model answers | Test yourself; mark confident or shaky |
| [decisions.md](decisions.md) | Each design decision, the alternatives, why | Answer "why did you do it this way?" |
| [interview/pitch.md](interview/pitch.md) | 30-second, 2-minute and 10-minute explanations | Practise out loud |
| [build-log.md](build-log.md) | What each task added, in plain English, with demo pictures | See how the project grew |
| [progress.md](progress.md) | What's built and what you've studied | Track the study stage |

## How to study (after the build)

Start with the three technical documents for the whole picture:
[architecture](../architecture.md),
[collision system](../collision_system.md) and
[replay system](../replay_system.md). Then go phase by phase, in plan
order:

1. Read the phase's **concept notes**.
2. Read each **lesson** with the code open beside it. For `[core]` tasks, do the
   "break it" exercise.
3. Take the phase's **quiz** without looking at the answers. Write
   `confident` or `shaky` on each **You** line.
4. Read the phase's **decisions** and practise saying each one out loud.
5. Ask Claude for a mock interview on the phase, then record your level in
   `progress.md`.

Repeat shaky questions at the start of each study session until they're
confident.

## Understanding levels

| Level | You can… | Interview question it answers |
| --- | --- | --- |
| L1 What | Say what it does and why the project needs it | "What does this component do?" |
| L2 How | Walk through the code line by line | "Walk me through this function." |
| L3 Why | Explain the alternatives and trade-offs | "Why a spatial hash and not a BVH?" |
| L4 Change | Modify or debug it without help | "How would you add rotation?" |

Targets: **L4** for tasks marked `[core]` in the plan (the ones interviewers
dig into), **L2** for the rest.

## Phases so far

| Phase | Lessons | Quiz | Concept notes |
| --- | --- | --- | --- |
| 0 Foundation | P0.1–P0.8 | [phase-0.md](quizzes/phase-0.md) | [build-systems](concepts/build-systems.md) |
| 1 3D scene | P1.1–P1.11 | [phase-1.md](quizzes/phase-1.md) | [transforms-and-matrices](concepts/transforms-and-matrices.md), [camera-and-projection](concepts/camera-and-projection.md), [lighting](concepts/lighting.md) |
| 2 World and pusher | P2.1–P2.12 | [phase-2.md](quizzes/phase-2.md) | [simulation-loop](concepts/simulation-loop.md), [randomness-and-seeds](concepts/randomness-and-seeds.md) |
| 3 Collision and physics | P3.1–P3.14 | [phase-3.md](quizzes/phase-3.md) | [collision-detection](concepts/collision-detection.md), [integration](concepts/integration.md), [collision-response](concepts/collision-response.md), [spatial-hashing](concepts/spatial-hashing.md) |
| 4 MuJoCo and shapes | P4.1–P4.11 | [phase-4.md](quizzes/phase-4.md) | [rotation-and-mujoco](concepts/rotation-and-mujoco.md), [interfaces-and-ownership](concepts/interfaces-and-ownership.md) |
| 5 Debug visualization | P5.1–P5.10 | [phase-5.md](quizzes/phase-5.md) | [debug-drawing](concepts/debug-drawing.md), [islands-and-union-find](concepts/islands-and-union-find.md), [profiling](concepts/profiling.md) |
| 6 Deterministic replay | P6.1–P6.9 | [phase-6.md](quizzes/phase-6.md) | [state-hashing](concepts/state-hashing.md), [replay](concepts/replay.md) |
| 7 Scenarios and occupancy | P7.1–P7.16 | [phase-7.md](quizzes/phase-7.md) | [occupancy-grids](concepts/occupancy-grids.md), [textures-and-uv-mapping](concepts/textures-and-uv-mapping.md), [settling-and-chain-reactions](concepts/settling-and-chain-reactions.md) |
| 8 Benchmarks | P8.1–P8.7 | [phase-8.md](quizzes/phase-8.md) | [percentiles-and-summaries](concepts/percentiles-and-summaries.md), [draw-calls-and-instancing](concepts/draw-calls-and-instancing.md) |
| 9 Sensor export | P9.1–P9.11 | [phase-9.md](quizzes/phase-9.md) | [depth-images](concepts/depth-images.md), [data-validation](concepts/data-validation.md); camera intrinsics and frustums in [camera-and-projection](concepts/camera-and-projection.md) |

**Note on Phase 0:** P0.1 and P0.2 lessons were written for the old workflow,
where you typed the code yourself; read them as explanations of what's in
`CMakeLists.txt` now.

## Architecture after Phase 1

```text
main ─> Application ── window, frame loop
          ├─ Input ──────> OrbitCamera ──> Camera (view + projection matrices)
          ├─ DemoScene ──> list of DrawItem {shape, transform, colour}
          └─ Renderer.draw(list, camera, size)
               ├─ Shader: lit, line
               └─ Mesh: box, cylinder, grid  <── PrimitiveFactory
```

- **`rubblesim_core`** (no OpenGL, unit tested): Transform, Camera, OrbitCamera,
  PrimitiveFactory.
- **`rubblesim`** (the app): Application, Input, DemoScene, Renderer, Shader,
  Mesh, Screenshot.
- Data flows one way: scene → renderer. Phase 2 replaces DemoScene with a World.

## Architecture after Phase 2

```text
main ─> CommandLine ─> Options
  └─> Application ── window, frame loop (or runHeadless: no window)
        ├─ loadScenario ─> Scenario (JSON) ─> buildScene ─> Scene {World, colours}
        │                                      └─ Generator + Random(seed)
        ├─ every frame:
        │    clock.advance(frame time) ─> PauseControl ─> n ticks
        │    each tick: World.step(InputSource.commandFor(tick))
        │               (KeyboardInput live, ScriptedInput for demos/tests)
        │    World.frame() ─> FrameSnapshot (read-only) ─> drawList ─> Renderer
        └─ ControlPanel (ImGui): shows the snapshot, returns actions
```

- **`rubblesim_core`** (no window or OpenGL, unit tested, headless): Transform,
  Camera, OrbitCamera, PrimitiveFactory, Object, World, Pusher, FixedStepClock,
  PauseControl, InputSource, FrameSnapshot, Scenario, SceneBuilder, Generator,
  Random, CommandLine.
- **`rubblesim`** (the app): Application, Input, KeyboardInput, ControlPanel,
  DemoScene, Renderer, Shader, Mesh, Screenshot.
- Determinism so far: fixed ticks, one command per tick, plain-data state in id
  order, seeded generation with a portable generator. Phase 3 adds collisions;
  Phase 6 adds state hashes and replay files.

## Architecture after Phase 3

```text
World.step(command)
  1. pusher: velocity and heading from the command
  2. SpatialHash.findPairs ──> makeContacts ──> wakeObjects
        (sorted pairs)          (normal, depth,   (hit or unsupported
                                 point, rel. vel.)  sleepers wake)
  3. accelerate: gravity, damping (awake loose objects)
  4. unblockedPusherVelocity (walls, pinned crates)
     solveContacts: floor + pair constraints, friction, restitution,
                    8 passes, warm-started from last step's ContactSet
  5. move by velocity; keepPusherOutOfStatics
  6. correctPositions (40% beyond 5 mm slop); nudgeUnsupported (tipping
     stand-in)
  7. resolveFloor
  8. updateSleep
  ──> state: objects, ContactSet (kept for warm starting)
  ──> contactRecords(): tick, pair, point, normal, relative velocity, strength
```

- **New in `rubblesim_core`:** Aabb, Broadphase (brute force, the test
  reference), SpatialHash, Contact (+ ContactRecord), Solver, Sleep, Support,
  Pusher contact rules.
- **Collision shape:** every object collides as its axis-aligned bounding box;
  no rotation in V1.
- **Determinism:** sorted pairs and contacts, fixed solver order, sorted grid
  entries, no memory addresses in any ordering; the grid is scratch space
  outside the world state.
- **Known limits, measured:** stacks soften past about 10:1 mass ratios; towers
  drop straight rather than tip; motion under 5 cm/s freezes when objects
  sleep. Phase 4 adds MuJoCo as a second engine with real rotation
  (decision D38).
- **Speed:** finding pairs for 4,000 objects takes 0.8 ms with the grid (39 ms
  brute force).

## Architecture after Phase 4

```text
World.step(command)
  pusher: velocity and heading from the command
  backend->step(state)          (PhysicsBackend: chosen by "physics")
    BoxBackend: the Phase 3 pipeline, unchanged (boxes, no rotation)
    MujocoBackend:
      1. (re)build the model if objects were added or changed
         (buildMujocoModel: WorldState -> mjSpec -> mjModel)
      2. reload mjData if the state was changed from outside
      3. drive the pusher's motors (2 velocity servos, 1 heading servo)
      4. mj_step x 4 (480 Hz, implicitfast); throw if unstable
      5. copy positions, rotations, velocities, spin back (from qpos/qvel)
      6. contacts: one per pair per tick (impulse, weighted point);
         sleeping pairs keep theirs
      7. sleep flags by RubbleSim's rule (a report only)
  ──> state: objects (now with quaternion rotation and spin), contacts
Renderer: drawParts splits capsules into a cylinder + 2 balls; UV sphere
```

- **New:** `PhysicsBackend` interface and factory, `BoxBackend`,
  `MujocoModel`, `MujocoBackend`, `Shape` (sphere, capsule, volumes),
  `DrawParts`; MuJoCo 4.1.0 fetched and built by CMake.
- **State:** rotation is a quaternion, plus angular velocity, rolling
  friction, density. Snapshots still hold RubbleSim's floats only, so a
  restore on MuJoCo is close to but not bit-exact with the original run
  (Phase 6 must decide).
- **Determinism:** each engine repeats itself bit for bit; MuJoCo results
  differ between debug and optimised builds.
- **Measured (P4.11):** a knocked tower ends 2.4 m high in the box engine,
  one crate high in MuJoCo; MuJoCo costs 11 to 135 µs a tick against the box
  engine's 2 to 3 µs.

## Architecture after Phase 5

```text
Application.tick()
  input: keys 1-8 toggle overlays; Space/N/R; panel actions
  timedStep x N  ──> World.step ──> backend (box engine times its
                                     broadphase + contacts: StepTimings)
  frame = World.frame()   read-only snapshot: objects, contacts,
                          grid cells, candidate count (spans, no copies)
  trails.record(frame)    app-side history, every 4 ticks, 2 s
  debugLinesFor(frame, trails, overlays) ──> DebugLines
      Scene layer (depth-tested): axes, bounds, grid cells, trails
      OnTop layer (drawn last):  contacts + normals, velocities,
                                 contact-graph links
  renderer.draw: meshes, then scene lines, then on-top lines
  ImGui panel: stats, contact table (clipper) + groups (union-find),
               timing graph + table, cameras, overlay checkboxes;
               object ids projected to screen (background draw list)
  profile.record(frame time, sections)   240-frame ring buffers
```

- **New:** `rendering/DebugLines` (+ GL `DebugLineBuffer`),
  `DebugOverlays`, `ScreenLabels`, `TrajectoryTrails`, `Overlays`;
  `sim/ContactGraph`; `profiling/ScopedTimer`, `FrameProfile`; virtual
  `PhysicsBackend::broadphaseGrid()` and `lastStepTimings()`.
- **Rule kept:** the simulation never knows it is being drawn or timed.
  Everything visual reads a snapshot; trails and timings live in the app;
  timings are written, never read by the physics, so replays stay exact.
- **Testing visuals:** offscreen screenshots checked pixel by pixel in
  Python (8 picture checks), each proven by planted bugs.
- **Measured (debug build):** the blocked doorway (30 objects) steps in
  about 0.19 ms: broadphase 0.05 ms, contacts 0.11 ms.

## Architecture after Phase 6

```text
Record (--record FILE)                   Replay (--replay FILE)
  timedStep(command)                       loadReplay: scenario + seed from file,
    recording.addCommand  (RLE runs)         checkReplayStart (hash, objects, build)
    world.step                             commands = ReplayInput (binary search)
    recording.addCheckpoint (every 60)     timedStep: step, then
  on exit: saveRecording (JSON v2)           verifier.check (checkpoints)
                                             keyframes.capture (every 120: World copy)
                                           timeline / keys / --seek:
                                             scrubTarget -> seekReplay -> seekTo
                                               (keyframe or carry on, re-simulate)
```

- **New in `rubblesim_core` (`replay/`):** StateHash (FNV-1a), Determinism
  (compareRuns, firstDifference), Recording (format v2, save/load), Player
  (ReplayInput, scenarioOf, checkReplayStart, ReplayVerifier), Keyframes,
  Timeline (seekTo, scrubTarget).
- **Command line:** `--check-determinism`, `--record`, `--replay`, `--seek`.
- **Guarantees, tested:** the same scenario, seed and commands give the same
  hash every tick, in one process and across processes, on both engines; a
  replay ends on the recorded hash and re-records to the same file; any
  sequence of jumps lands on the straight run's state; a replay scrubbed
  backwards still matches every checkpoint.
- **Limits:** replays are exact only in the same kind of build (debug and
  optimised round differently); MuJoCo keyframes cost about 340 KB each,
  so very long MuJoCo replays would need a keyframe cap.

## Architecture after Phase 7

```text
scenario file: objects, generate, random_objects, room, look,
               path, drive, run_seconds
      |
buildScene -> World (box engine or MuJoCo)
      |
input: ScriptedInput(driveKeys)  |  TakeoverInput(script, keyboard)  |  ReplayInput
      |
timedStep: world.step -> settling.record -> runMetrics.record -> samplePath
      |                                                     (floor map every 0.25 s)
metricLines(): occupancy, path, over time, flattest, settling, metrics
      -> headless report  |  screenshot  |  window at run_seconds (then pause)

drawing (reads a snapshot only):
  drawList: textured objects + robot model (RobotAnimator pose) + decals
  debugLinesFor: overlays 1-9 (9 = occupancy squares + path outline)
  Renderer: scene into a 240-row FBO -> blit GL_NEAREST -> ImGui panel
  panel: floor map Start/Now, path line and curves, settling, metrics
```

- **New in `rubblesim_core`:** `sim/` Occupancy (grid, clearance,
  baseline map), PathTimeline, Settling, RunMetrics, the catalogue and
  random object sets, the room; `rendering/` Image, RobotModel,
  RobotAnimator, PixelLook, OccupancyView.
- **Scenarios:** blocked doorway (box engine), stack collapse (MuJoCo),
  narrow path (box), pipe and plank jam (MuJoCo), plus the random room.
- **Guarantees, tested:** each scripted scenario prints identical metrics
  in two headless processes and a drawn run; replay jumps restart the
  measurements; the views match the maps pixel for pixel.
- **Limits:** drives are open-loop (fragile on chaotic piles); settling
  times are sensitive to inputs; the window's end-of-run report is the same
  code as the tested modes but isn't itself run by the tests.

## Architecture after Phase 8

```text
configs/bench_<N>.json  <- scripts/make_bench_configs.py (one recipe)
        |
rubblesim --benchmark [--headless] [--warmup W] [--ticks N]
          [--csv frames.csv] [--summary row.csv]
   per tick: world.step (timed alone) -> [draw offscreen + glFinish]
             -> BenchmarkSample -> BenchmarkRecorder (drops warm-up)
   end:      summarise (p50/p95/max, fps = frames / time, means)
             writeBenchmarkCsv, writeSummaryCsv
        |
scripts/run_benchmark.sh  (Release; sizes x {headless, drawn} x 3 runs)
   -> benchmarks/results/raw/*.csv, summary.csv
   -> scripts/benchmark_table.py -> README table (ctest --check)

Renderer (P8.6): batchItems -> DrawBatch{mesh, texture, tiling, InstanceData[]}
   -> one glDrawElementsInstanced per batch; decals one by one
```

- **New in `rubblesim_core`:** `profiling/` Benchmark, BenchmarkCsv,
  BenchmarkSummary, Hardware; `rendering/` Batching. In the app:
  OffscreenTarget, `runBenchmark`, instanced Mesh drawing.
- **Results (Release, M4):** 500 objects: 0.041 ms a step, 0.443 ms a
  drawn frame (p95 0.507), 5 draw calls.
- **Guarantees, tested:** the benchmark's final state equals a plain run's;
  the summary equals Python's percentiles on the CSV; 50 and 500 objects
  make the same number of draw calls; the README table matches the CSV;
  the percentile code is clean under AddressSanitizer.
- **Limits:** numbers are for one machine; tiny (microsecond) timings are
  noisy; drawn benchmarks run offscreen (no compositor or vsync).

## Architecture after Phase 9

```text
scenario "sensor" -> SensorSpec -> sensorCamera / projectToPixel / intrinsicsOf
        |
Application::captureSensor (offscreen, the sensor's size)
   colour pass  -> glReadPixels -> fromBottomUpRows -> Image (rgb)
   depth buffer -> depthFromBuffer (linearise, mm) -> DepthImage
   R32UI pass (id.vert/frag, maskId = id + 1) -> idsFromBuffer -> IdImage
        |                                   |
   exports (files)                     live view (overlay 0, P9.10)
   --sensor/--depth/--ids                Sensor window: camera, depth,
   --occupancy/--heatmap                 ids, contacts (markContacts);
   --poses/--contacts (posesJson,        frustum lines (addSensorFrustum);
     contactsJson, exact floats)         10 Hz
   --metadata (metadataJson: scope fields, intrinsics, conventions)
        |
--export-frame N... [--output DIR]  (P9.9)
   output/scenario_NNNN/  metadata.json replay.json benchmark.csv
                          export_stats.csv frames/<kind>/frame_<tick>.*
   depth and ids as 16-bit PNG (savePng16); self-check at the end
--check-export DIR  (P9.11): checkExportFolder -> problems as sentences
```

- **New in `rubblesim_core`:** `export/` FrameExport, Metadata,
  OutputLayout, ExportCheck, ExportStats; `rendering/` Sensor,
  SensorView, Depth, IdMask, HeatmapView; Image gains PNG writing,
  16-bit PNG and row flipping; `sim/` ContactHeatmap. In the app:
  the ID render pass, `captureSensor`, the export run and the Sensor
  window.
- **Guarantees, tested:**
  - depth matches analytic ray casts to under a millimetre;
  - mask ids land on their objects;
  - poses projected through the metadata's intrinsics hit their mask
    pixels;
  - exporting twice, or exporting from the export's own replay, gives
    byte-identical files;
  - the single-file options and the layout agree;
  - every export passes schema and cross-file checks, and seven kinds of
    damage are caught;
  - the live window shows exactly the exported pictures.
- **Costs (Release, M4):** about 22 ms and 82 KB a frame for all seven
  outputs at 640 × 480; PNG compression is the largest part.
- **Limits:**
  - no lens distortion or sensor noise (the depth is perfect);
  - videos wait for Phase 10;
  - the live view reads back synchronously (PBOs would avoid the stall);
  - the 10 Hz limit isn't tested automatically.


## Architecture after Phase 10

Phase 10 added no new simulation code. It made the project presentable,
measured and checkable.

```text
recordings (replay JSON)
   |-- rubblesim --video DIR --fps N -> PNG sequence -> ffmpeg (H.264) ... make_video.sh
   |-- make_demo_video.py: shots + captions (ProggyClean) + cards -> concat -> 74 s MP4
   `-- export_demo_frames.sh -> output/scenario_NNNN/ (P9 layout)

measurements (benchmarks/results/*.csv)
   summary.csv   <- run_benchmark.sh      -> README benchmark table (benchmark_table.py)
   scenarios.csv <- results_tables.py measure  -> docs/results.md + README
   exports.csv   <- results_tables.py measure     (the scope's three tables)

documents  docs/architecture.md, collision_system.md, replay_system.md,
           results.md, limitations.md, technical_report.md, README.md
   checked by tests/check_docs.py: links and anchors, module names (exact
   case), constants quoted vs the code, report numbers vs the CSVs, README
   sections / GIF / options

delivery   LICENSE (MIT) · .github/workflows/ci.yml (Linux + macOS, ctest -LE gpu)
           scripts/clean_machine_check.py: fresh clone, every README command
```

- **New in the program:**
  - `--video`, `--fps`, `--camera` and `--panel-sections`;
  - `--show debug` and `--hide`;
  - the compact panel, with everything starting off.
- **New scripts:**
  - `run_demo.sh` and `export_demo_frames.sh`;
  - `make_video.sh` and `make_demo_video.py`;
  - `make_textures.py`;
  - `results_tables.py` and `clean_machine_check.py`.
- **Guarantees, tested:**
  - the demos' retro look leaves their worlds byte-identical;
  - videos are drawn from recordings at fixed ticks;
  - every number in the documents matches the code or the saved
    measurements;
  - the project builds and passes its checks on Linux (GCC 13) and macOS;
  - a fresh clone works by following the README alone.
- **Found and fixed by the second platform:** a missing include, a
  GCC-only warning, and test limits that were too tight. One result was
  wrong: the jam's settling was a lucky quiet moment, and it is now
  reported as still moving.
- **Limits:**
  - CI can't run the drawing checks (no GPU);
  - the first CI run on GitHub happens when the code is pushed;
  - the demo video needs ffmpeg and Pillow.
