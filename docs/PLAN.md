# RubbleSim implementation plan

This is the working plan from today's code to the finished project described in
[RubbleSim Project Scope.pdf](../RubbleSim%20Project%20Scope.pdf). The PDF says
**what** to build. This file says **in what order, how, and when it counts as
done**.

Written 2026-11-26 against commit `0334ba9`. Phase 4 (MuJoCo backend) added
2026-12-04 at the learner's request; later phases were renumbered by one.

## How we use this plan

1. Take the first unchecked task in the lowest unfinished phase.
2. Follow the build-first workflow in [CLAUDE.md](../CLAUDE.md): Claude builds
   one task at a time, tests it in the background, commits it, and records the
   lesson, concepts and quiz in [docs/study/](study/study-guide.md). Tasks marked
   `[core]` are the interview-critical ones: their lessons go deepest, and they
   are studied to level L4 after the build; the rest to L2.
3. A task is done when it builds without new warnings, its tests pass, and its
   lesson and quiz are recorded.
4. Tick its box (`[x]`), then run `python3 scripts/plan_dashboard.py`.
5. A phase is done only when its **Done when** line is true. Do not start the
   next phase before that.
6. If a decision below turns out wrong, change it here first, then change code.

Task lines have the form `- [ ] **P1.1 Title** — detail`, with `[core]` at the
start of the detail for core tasks. The dashboard script reads that format, so
keep it.

## Finished product

The project succeeds when it can honestly claim:

> A real-time C++ simulation and rendering sandbox for robot–debris interaction,
> with custom broadphase collision, contact visualization, deterministic replay,
> benchmark telemetry, and synthetic map export.

| Target | Value |
| --- | --- |
| Language and renderer | C++20, OpenGL 3.3 real-time viewer |
| Physics | Our own box solver, plus MuJoCo for objects that roll, tip and stack by shape; chosen per scenario |
| Scenarios | Blocked doorway, stack collapse, narrow path |
| Objects per scene | 50–250 (500 if practical) |
| Broadphase | Spatial hash grid |
| Debug overlays | Contacts, normals, bounding boxes, grid cells |
| Replay | Deterministic from seed and input commands |
| Exports | RGB, depth, object ID, occupancy, contact heatmap, poses, contacts |
| Metrics | FPS, p50/p95 frame time, simulation, contact and render time |
| Deliverables | 60–90 s demo video, README with measured tables, technical report |

## Starting point

Already working:

- CMake project that fetches GLFW 3.4, GLAD 2.0.8 and GLM 1.0.3
- GLFW window with an OpenGL 3.3 core context
- Application loop (`startup`, `tick`, `update`, `render`, `shutdown`) with frame delta timing
- Shader compile and link with error reporting; one colored triangle
- `Transform` struct (written, not yet used)

## Schedule

Hours are estimates and include the learning loop (about 30% on top of build
time). Dates assume **10 focused hours per week** from Monday 2026-11-30 and
ignore holidays. If your weekly hours differ, rescale the dates.

| Phase | Name | Hours | Cumulative | Target week ending |
| ---: | --- | ---: | ---: | --- |
| 0 | Foundation | 5 | 5 | 2026-12-06 |
| 1 | 3D scene | 16 | 21 | 2026-12-20 |
| 2 | World, pusher and config | 16 | 37 | 2026-12-27 |
| 3 | Collision and physics | 23 | 60 | 2027-01-10 |
| 4 | MuJoCo backend | 22 | 82 | 2027-01-24 |
| 5 | Debug visualization | 13 | 95 | 2027-02-07 |
| 6 | Deterministic replay | 13 | 108 | 2027-02-14 |
| 7 | Look, objects, scenarios and occupancy | 30 | 138 | 2027-03-14 |
| 8 | Benchmarks | 9 | 147 | 2027-03-21 |
| 9 | Sensor and map export | 16 | 163 | 2027-04-04 |
| 10 | Demo and documentation | 13 | 176 | 2027-04-11 |

The PDF budgets 60–100 hours over four weeks. This plan totals 176 hours because
it adds tests, foundation work, the learning loop and the MuJoCo backend. See [Scope control](#scope-control) for cuts.

Phases 1–2 match the PDF's week 1, phases 3 and 5 its week 2, phases 6–7 its
week 3, and phases 8–10 its week 4. Phase 4 (MuJoCo) is an addition beyond the
PDF. Replay comes before scenarios here so that physics
bugs found while tuning scenarios can be reproduced.

## Technical decisions

These are settled defaults. They fill gaps the PDF leaves open.

### Structure

- **Two targets.** `rubblesim_core` is a static library with no OpenGL or GLFW:
  simulation, collision, physics, replay, profiling and CPU map export.
  `rubblesim` is the app: window, input, rendering and UI. Tests and headless
  benchmarks link only the core.
- **Layout.** Headers in `include/rubblesim/<module>/`, sources in
  `src/<module>/`. Modules: `app`, `sim`, `collision`, `physics`, `rendering`,
  `replay`, `profiling`, `export`, `ui`.
- **One-way data flow.** The simulation produces a read-only frame snapshot.
  Renderer, profiler and exporters read it and never write to the world.

### Dependencies (fetched by CMake, pinned to a tag)

| Need | Library | Added in |
| --- | --- | --- |
| Tests | doctest, run through CTest | Phase 0 |
| Debug UI | Dear ImGui (GLFW and OpenGL3 backends) | Phase 2 |
| JSON | nlohmann/json | Phase 2 |
| Shape-aware physics | MuJoCo 4.1.0 (Apache 2.0) | Phase 4 |
| PNG writing | stb_image_write | Phase 9 |

Collision shapes are generated in code. A model loader (for the low-poly retro
art) is decided at P10.1.

### Simulation conventions

- Units are meters, seconds and kilograms. Y is up; the floor is the plane y = 0.
- Fixed timestep of 1/120 s, stored in the scenario config.
- Object IDs are assigned in creation order, never reused, and index a `std::vector`.
- The pusher is kinematic: input sets its velocity and debris cannot move it.
- Live keys, scripts and replays all produce the same `InputCommand` per tick.

### Determinism rules

The guarantee is: **same binary, same machine, same config and commands gives
identical state.** Matching results across compilers or CPUs is not claimed.

- No wall-clock time inside the simulation.
- Randomness comes from one seeded `std::mt19937`. Convert its output to floats
  with our own function; standard distributions differ between libraries.
- Never let `unordered_map` iteration order affect results. Sort candidate pairs
  by `(idA, idB)` before solving.
- Build the core with `-ffp-contract=off` and without `-ffast-math`.
- MuJoCo keeps the same guarantee (same build, same machine): it is
  single-threaded here, and its whole state is one `mjData` we can copy. P4.10
  tests it.
- All state that changes over time lives in one copyable struct, so snapshots are
  complete: bodies, sleep timers, RNG, tick, heatmap and cleared-path masks.

### Physics model

Two engines behind one interface (`PhysicsBackend`, P4.3); each scenario picks
one with `"physics": "box"` or `"physics": "mujoco"`.

**Box engine (ours, Phase 3):**

- Collision uses axis-aligned boxes for every shape. Cylinders and rubble are
  drawn as their shape and collide as their box. Rotated shapes use the enclosing
  box. No angular velocity.
- Solver: gravity, semi-implicit Euler, sequential impulses over about 8
  iterations, Coulomb-style friction clamp, restitution, positional correction
  with a small slop, then sleeping.
- Without rotation a box cannot topple. A **support heuristic** nudges a box off
  its support when its center is not above the supporting overlap. Document it
  as a heuristic.
- Cap pusher speed so it moves less than half the thinnest object per tick, which
  avoids tunneling.

**MuJoCo engine (Phase 4):** the product's main engine, for the learner's
vision of a robot pushing everyday objects that behave by shape (balls and
pipes roll, cubes stack, a ball on a cube rolls off).

- Real rotation; shapes collide as themselves: sphere, capsule, cylinder, box.
  Detailed art collides as the nearest simple shape (radio = box, pipe =
  capsule).
- Mass from density × volume unless the scenario gives a mass. Rolling friction
  (contact dimension 6) so balls slow down.
- The pusher is a **motor-driven body**: two sliding joints and a turning one,
  each with a force-limited motor, so walls and pinned crates stall it like a
  real robot (P4.7, decision D45; first planned as a mocap body).
- MuJoCo takes 4 steps per tick (480 a second) with the implicitfast
  integrator: at 120 a second, objects squeezed against walls were thrown over
  them (D46).
- The model is built in code from our JSON scenario (`mjSpec`); no MJCF files.
- Our contact records, sleep rules and snapshots are filled from MuJoCo's data,
  so debug views, replay and exports work with both engines.

### Definitions the PDF does not give

| Term | Definition used here |
| --- | --- |
| Frame ID | The simulation tick number |
| Dirty object | An object whose transform changed during the tick |
| Contact strength proxy | Accumulated normal impulse for the pair in that tick (MuJoCo: normal force × timestep) |
| Cleared cell | In the path region, occupied at tick 0 and free now |
| Path cleared % | Cleared cells ÷ initially occupied cells in the path region |
| Settling time | Time from the first pusher contact until every dynamic body is asleep and stays asleep |
| Percentiles | Nearest-rank over measured frames, after discarding warm-up |

## Phase 0 — Foundation (5 h)

Goal: a clean base that is easy to extend and test.

- [x] **P0.1 Check Python at configure time** — fail in CMake with a clear message if `jinja2` is missing; GLAD needs it.
- [x] **P0.2 Set build defaults** — default to a Debug build type when none is given; enable `-Wall -Wextra` on our targets only.
- [x] **P0.3 Split core and app** — create `rubblesim_core` and make `rubblesim` link it.
- [x] **P0.4 Add test harness** — fetch doctest, add `tests/`, `enable_testing()`, and one test for `Transform` defaults.
- [x] **P0.5 Add formatting** — install clang-format, add `.clang-format`, format all sources.
- [x] **P0.6 Tidy the repo** — untrack both `.DS_Store` files; ignore `output/` and `.herdr/output/`.
- [x] **P0.7 Add build script** — `scripts/build.sh` configures, builds and runs tests.
- [x] **P0.8 Update README status** — say what works today and list `jinja2` as a prerequisite.

**Done when:** a build from an empty directory succeeds and `ctest` runs one passing test.

## Phase 1 — 3D scene (16 h)

Goal: look around a 3D arena. Concepts: model/view/projection matrices, depth testing, indexed meshes.

- [x] **P1.1 Shader class** — move compile and link code into `rendering/Shader`; load `shaders/basic.vert` and `basic.frag` from files.
- [x] **P1.2 Mesh class** — own the vertex array, vertex buffer and index buffer; delete copy, allow move.
- [x] **P1.3 Box primitive** — generate a cube with per-face normals in `PrimitiveFactory`.
- [x] **P1.4 Model matrix** — [core] build it from `Transform`; unit test translation, rotation and scale order.
- [x] **P1.5 Camera** — [core] view and perspective matrices; use framebuffer size for aspect ratio.
- [x] **P1.6 Draw a 3D cube** — enable depth testing and clear the depth buffer (viewport resizing already works).
- [x] **P1.7 Camera controls** — orbit, pan and zoom with the mouse through `app/Input`.
- [x] **P1.8 Basic lighting** — one directional light plus ambient; per-object color uniform.
- [x] **P1.9 Floor grid** — draw grid lines at y = 0 with a separate line shader.
- [x] **P1.10 Cylinder primitive** — generate a capped cylinder for pipes.
- [x] **P1.11 Renderer class** — draw a list of (mesh, transform, color); remove GL calls from `Application` apart from setup.

**Done when:** a lit floor, walls, boxes and cylinders are visible and the camera orbits smoothly.

## Phase 2 — World, pusher and config (16 h)

Goal: drive a pusher around a scene loaded from a file. Concepts: fixed-step loop, separating state from drawing.

- [x] **P2.1 Object state** — `sim/Object` with id, shape, transform, velocity, mass, friction, restitution, static and sleeping flags, bounds.
- [x] **P2.2 World class** — [core] owns the objects and the tick counter; `step(InputCommand)` advances exactly one tick.
- [x] **P2.3 Fixed timestep loop** — [core] accumulator in `tick()`, at most 8 catch-up steps per frame.
- [x] **P2.4 Pause and single step** — both act on simulation ticks.
- [x] **P2.5 Input commands** — `InputCommand` struct and an input-source interface for keyboard and script.
- [x] **P2.6 Robot pusher** — kinematic blade driven by commands, with a capped speed.
- [x] **P2.7 Frame snapshot** — renderer reads a read-only view of the world.
- [x] **P2.8 Scenario loader** — JSON with name, seed, timestep, arena, pusher, objects or generation rules, gravity, damping, cell size, cameras, outputs; report errors clearly. Add a first `configs/blocked_doorway.json`.
- [x] **P2.9 Seeded generation** — place boxes, planks, pipes, rubble, crates and barriers from the seed.
- [x] **P2.10 ImGui panel** — tick, object count, FPS, pause, step, reset and camera presets.
- [x] **P2.11 Command line** — `--scenario`, `--seed`, `--ticks`, `--headless`.
- [x] **P2.12 Tests** — fixed-step integration, config parsing and same-seed generation.

**Done when:** `./build/rubblesim --scenario configs/blocked_doorway.json` opens an arena where the keyboard moves the pusher and reset restores the start state.

## Phase 3 — Collision and physics (23 h)

Goal: debris reacts, stacks hold, scenes settle. Concepts: broadphase and narrowphase, impulses.

- [x] **P3.1 AABB type** — [core] overlap, union and construction from a transform, with tests for touching and separated boxes.
- [x] **P3.2 Gravity and integration** — [core] semi-implicit Euler with damping; floor contact.
- [x] **P3.3 Brute-force pairs** — all-pairs broadphase, kept as the reference for testing.
- [x] **P3.4 Contact generation** — [core] normal from the smallest overlap axis, point at the center of the overlap region, penetration depth.
- [x] **P3.5 Impulse solver** — [core] mass-weighted normal impulse with restitution, iterated in sorted pair order.
- [x] **P3.6 Position correction** — remove penetration gradually with a slop allowance.
- [x] **P3.7 Friction** — tangential impulse limited by the normal impulse.
- [x] **P3.8 Pusher contacts** — infinite-mass kinematic response.
- [x] **P3.9 Sleeping** — sleep after staying under motion thresholds; wake on contact with a moving body or lost support.
- [x] **P3.10 Support heuristic** — nudge boxes whose center is not above their support.
- [x] **P3.11 Spatial hash grid** — [core] insert bounds into cells, deduplicate and sort pairs; keep the floor out of the grid.
- [x] **P3.12 Compare broadphases** — test that the hash finds every overlapping pair the brute force finds, over many seeds.
- [x] **P3.13 Contact records** — tick, object pair, position, normal, relative velocity, strength proxy.
- [x] **P3.14 Stability tests** — a 5-box stack stays put for 10 s; a pushed scene falls asleep; no body leaves the arena.

**Done when:** the pusher moves and scatters debris, a stack stands still until hit, and the scene comes to rest without jitter.

**Visual checkpoint (Claude alerts the learner here):** now that things move, decide on early visual upgrades that help judge the physics: shadows (is a box touching the floor?) and multisampling for smoother edges (main view only; P9.4's ID mask must stay unsmoothed). Everything else waits for P10.1.

**Checkpoint outcome (2026-12-04):** the learner chose realism first: objects that behave by shape, through MuJoCo (new Phase 4), with retro-style art at P10.1. Shadows and multisampling weren't taken; they can be added at any time.

## Phase 4 — MuJoCo backend (22 h)

Goal: everyday objects behave by shape. Concepts: rigid-body rotation,
quaternions, inertia, model and data, mocap bodies.

- [x] **P4.1 MuJoCo trial** — outside the repo: build MuJoCo, push a ball, a cube and a pipe with a mocap block; check rolling, stacking and repeatability on this Mac.
- [x] **P4.2 Fetch MuJoCo** — pinned tag through CMake, linked into the core; no change in behaviour.
- [x] **P4.3 Physics backend interface** — [core] `World` steps through a `PhysicsBackend`; Phase 3's solver becomes the box backend; scenarios choose `"physics"`.
- [x] **P4.4 Rotation in the world state** — [core] orientation as a quaternion and angular velocity in `Object`; the box backend keeps them fixed; snapshots stay plain data.
- [x] **P4.5 Shapes and materials** — sphere, capsule and cylinder in scenarios; density, friction, rolling friction and bounciness per object.
- [x] **P4.6 Build the MuJoCo model** — [core] scenario to `mjSpec`: floor, walls, free bodies, the pusher as a mocap body.
- [x] **P4.7 Step and sync** — [core] commands move the mocap pusher; MuJoCo steps at our timestep; poses and velocities copied back into objects. *(Built: the pusher became a motor-driven body and MuJoCo takes 4 steps per tick; D45, D46.)*
- [x] **P4.8 Contacts and sleeping** — MuJoCo contacts into `ContactRecord`; our sleep and settling rules on its velocities. *(Built: one contact per pair per tick; sleeping pairs keep their contact; D47.)*
- [x] **P4.9 Draw what rotates** — sphere and capsule meshes; orientation in the model matrix. *(Built: a capsule is drawn as a cylinder and two balls, D48; rotation was already in the model matrix since P4.4.)*
- [x] **P4.10 Shape behaviour tests** — a ball rolls and slows; a ball on a cube rolls off; a pipe rolls sideways, not lengthwise; cubes stack; the same run twice is identical.
- [x] **P4.11 Compare the engines** — one box scene through both; table of settling time, displacement and contact counts; note where and why they differ.

**Done when:** one switch in a scenario runs it on either engine, the shape tests pass, and a MuJoCo run repeats exactly on this machine.

## Phase 5 — Debug visualization (13 h)

Goal: see why anything happened. The PDF calls this the most important view.

- [x] **P5.1 Debug draw** — batched colored lines uploaded once per frame (core profile on macOS limits line width to 1).
- [x] **P5.2 Bounds and sleep state** — wireframe boxes colored by static, awake or asleep.
- [x] **P5.3 Contacts and normals** — points and normal arrows scaled by strength.
- [x] **P5.4 Velocity arrows** — per awake body.
- [x] **P5.5 Grid cells** — show occupied spatial-hash cells (box engine; MuJoCo has its own broadphase).
- [x] **P5.6 Collision pairs and graph** — lines between touching objects plus a contact list in ImGui.
- [x] **P5.7 Object IDs** — labels projected to screen space.
- [x] **P5.8 Trajectory trails** — recent positions of moving bodies.
- [x] **P5.9 Overlay toggles** — each overlay switchable by key and panel.
- [x] **P5.10 Timing panel** — scoped CPU timers for simulation, broadphase, contact and render; frame-time graph; candidate and contact counts.

**Done when:** every contact in a collision can be inspected on screen while paused and single-stepping.

## Phase 6 — Deterministic replay (13 h)

Goal: record once, reproduce exactly, scrub anywhere.

- [x] **P6.1 State hash** — [core] hash the bits of transforms, velocities, sleep flags and contact pairs each tick.
- [x] **P6.2 Determinism test** — run one seed and command stream twice; report the first differing tick and object.
- [x] **P6.3 Recorder** — save seed, initial states, timestep, full config and the command per tick (`--record`).
- [x] **P6.4 Player** — rebuild the world from the file and feed recorded commands (`--replay`).
- [x] **P6.5 Replay verification** — store periodic hashes in the file and warn on mismatch.
- [x] **P6.6 Keyframes** — [core] snapshot the full state every 120 ticks in memory.
- [x] **P6.7 Timeline scrubbing** — [core] restore the nearest keyframe and re-simulate to the chosen tick.
- [x] **P6.8 Replay controls** — play, pause, step, scrub, camera switching and overlays during playback.
- [x] **P6.9 Scrub test** — state reached by scrubbing equals state reached by playing straight through.

**Done when:** a recorded run replays with matching hashes at every checked tick, including after scrubbing backwards.

## Phase 7 — Look, objects, scenarios and occupancy (30 h)

Goal: three distinct, repeatable demonstrations with numbers attached, in the
retro look. P7.2–P7.9 were added on 2026-12-05 at the learner's request: the
visual pass and a varied object set, moved forward from P10.1 and built from
the learner's sprites (reviewed in [docs/design/asset-review.md](design/asset-review.md)).
Art: the 2D!PIXX tileset (CC BY 4.0, credited) and Claude's own pixel
textures redrawn in the sprites' style (the other sprites are watermarked or
unlicensed).

- [x] **P7.1 Occupancy grid** — [core] rasterize bounds top-down into free, occupied, robot and cleared cells in the core.
- [x] **P7.2 Textures** — [core] UV-mapped box, cylinder and sphere meshes; images loaded from PNG; textured shading with nearest filtering for crisp pixels; a `texture` per scenario object.
- [x] **P7.3 Asset pack** — the tileset (credited) and pixel textures for every object, the robot and the room, drawn in the sprites' style; `assets/CREDITS.md`.
- [x] **P7.4 Object catalogue** — the 14 kinds from the sprite review with real sizes, masses, friction, bounciness and textures.
- [x] **P7.5 Random object sets** — [core] each run draws a different combination (kinds, counts, colours, places) from the catalogue with a fresh, printed seed; `--seed` repeats a run; recordings keep it.
- [x] **P7.6 Room** — plank floor, walls with window and door, rug, furniture against the walls.
- [x] **P7.7 Robot model** — a low-poly robot in the sprite's design, holding the blade.
- [x] **P7.8 Robot animation** — walk cycle from its speed; leans into a push when the blade is in contact; leans back when reversing.
- [x] **P7.9 Pixel look** — render at low resolution and scale up with nearest filtering, so every art style matches.
- [x] **P7.10 Occupancy view** — top-down panel with a cleared-path overlay and before/after comparison.
- [ ] **P7.11 Blocked doorway** — finish `blocked_doorway.json`; blade clears a passage; report path cleared %.
- [ ] **P7.12 Stack collapse** — `stack_collapse.json`; one hit starts a chain reaction; report settling time.
- [ ] **P7.13 Narrow path** — `narrow_path.json`; clutter shifts or jams in a corridor; occupancy over time.
- [ ] **P7.14 Scripted runs** — one command script per scenario so the demo repeats exactly.
- [ ] **P7.15 Scenario metrics** — object count, contact pairs, displacement, contact graph density, settling time, path cleared.
- [ ] **P7.16 Pipe and plank jam (optional)** — a fourth stress scene.

**Done when:** all three scripted scenarios run headless and interactively and print the same metrics each run.

## Phase 8 — Benchmarks (9 h)

Goal: honest measurements, taken before visual polish.

- [ ] **P8.1 Benchmark configs** — seeded scenes with 50, 100, 250 and 500 objects.
- [ ] **P8.2 Benchmark mode** — `--benchmark`, fixed tick count, one tick per frame, vsync off, warm-up discarded; headless variant for simulation only.
- [ ] **P8.3 CSV output** — frame, total, simulation, broadphase, contact, render and export ms; active, candidate, contact and dirty counts; draw calls; scenario, seed, tick, build type, hardware.
- [ ] **P8.4 Summaries** — [core] average FPS, p50, p95, max, average broadphase, render and contact pairs; test the percentile code.
- [ ] **P8.5 Run script** — `scripts/run_benchmark.sh` runs every size in Release.
- [ ] **P8.6 Fix the worst hotspot** — profile, change one thing, record before and after (instanced rendering only if draw calls dominate).
- [ ] **P8.7 Record results** — fill the performance table from real runs.

**Done when:** one command regenerates the benchmark CSVs and the README table matches them.

## Phase 9 — Sensor and map export (16 h)

Goal: write robot-relevant data for any chosen frame. Concepts: framebuffers, reading pixels back.

- [ ] **P9.1 Offscreen framebuffer** — fixed sensor camera at a fixed resolution, independent of the window.
- [ ] **P9.2 RGB export** — PNG, flipped to top-left origin.
- [ ] **P9.3 Depth export** — [core] linearize to meters and save 16-bit PGM in millimeters (stb cannot write 16-bit PNG); add an 8-bit preview PNG.
- [ ] **P9.4 Object ID mask** — integer render target; save IDs without blending or antialiasing.
- [ ] **P9.5 Occupancy export** — PNG from the core grid, no OpenGL needed.
- [ ] **P9.6 Contact heatmap** — accumulate impulse per cell over time; export a top-down PNG.
- [ ] **P9.7 Pose and contact JSON** — per frame, following the PDF schema.
- [ ] **P9.8 Metadata** — `metadata.json` with every field in the PDF schema.
- [ ] **P9.9 Output layout** — write `output/scenario_0001/` as the PDF describes; support `--export-frame`.
- [ ] **P9.10 Sensor view** — show depth, ID or contact output in the app, with the camera frustum in the main view.
- [ ] **P9.11 Export checks** — validate schemas, confirm mask IDs exist in the pose file, time each export and record file sizes.

**Done when:** replaying a recording and exporting a frame twice produces matching poses, contacts and maps.

## Phase 10 — Demo and documentation (13 h)

Goal: a stranger understands the project in two minutes.

- [ ] **P10.1 Visual pass** — readable colors, clear overlays, sensible default cameras (the retro look, robot and objects were built in P7.2–P7.9). Claude alerts the learner before starting: appearance and animation decisions.
- [ ] **P10.2 Demo scripts** — `scripts/run_demo.sh` and `scripts/export_demo_frames.sh`.
- [ ] **P10.3 Replay video** — export an image sequence and encode MP4 with ffmpeg.
- [ ] **P10.4 Demo video** — 60–90 s following the 13 steps in section 20 of the PDF.
- [ ] **P10.5 Technical docs** — `docs/architecture.md`, `collision_system.md`, `replay_system.md`.
- [ ] **P10.6 Results and limitations** — `docs/results.md` and `docs/limitations.md` with all three required tables.
- [ ] **P10.7 Technical report** — what was built, how it was measured, what is simplified.
- [ ] **P10.8 README** — demo GIF, diagram, screenshots, build and run commands, measured tables, key bindings, future work.
- [ ] **P10.9 License and CI** — choose a license; GitHub Actions build and headless tests (optional).
- [ ] **P10.10 Clean-machine check** — fresh clone, follow only the README, run every command in it.

**Done when:** every row of the [Finished product](#finished-product) table is demonstrably true.

## Quality gates

Before each commit that changes C++:

1. Format the touched files.
2. Build Debug with no new warnings.
3. Run `ctest`.

At the end of each phase, also build Release, run the app, and from phase 8
onward run a short benchmark.

## Risks

| Risk | Sign | Response |
| --- | --- | --- |
| Stacks jitter or explode | Phase 3 stability tests fail | More solver iterations, smaller timestep, more slop |
| Collapse looks unconvincing without rotation | Boxes slide but never fall | Box engine: tune the support heuristic. Product scenes use MuJoCo (Phase 4) |
| MuJoCo doesn't fit | P4.1 trial fails to build, roll or repeat | Stop before P4.2; fall back to the box engine, or try Jolt Physics |
| Two engines double the work | Features written twice | Everything after Phase 4 reads only `ContactRecord`, snapshots and objects, never an engine directly |
| Replay diverges | Hash mismatch | Compare per-tick hashes; check ordering, uninitialized fields and state missing from snapshots |
| Phase 3 overruns | Past 30 h | Keep AABB only, simplify friction, ship brute force first and hash second |
| macOS OpenGL limits | Feature unavailable | Stay within OpenGL 3.3; no compute shaders |
| Scope creep | Work not listed here | Add it to future improvements instead |

## Scope control

If time runs short, cut in this order:

1. Pipe and plank jam (P7.8)
2. Continuous integration (part of P10.9)
3. 500-object benchmark
4. Replay video (P10.3)
5. Trajectory trails and on-screen ID labels (P5.7, P5.8)
6. In-app sensor view (P9.10), keeping file export

Never cut replay, profiling, debug overlays or benchmark tables.

Out of scope: writing a full physics engine ourselves (we use MuJoCo), deformables, fluids, fracture,
photorealism, robot kinematics, learning of any kind, SLAM, path planning,
ROS 2 and engine integrations.

After V1 only: OBB and capsule collision in the box engine, GPU picking, BVH broadphase, ROS 2
bridge, Isaac Sim comparison, planner over occupancy maps.
