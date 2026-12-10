# RubbleSim architecture

RubbleSim is a real-time C++20 simulator of a robot blade pushing debris.
This document covers how the program is put together, how one frame runs,
and the rules that keep it deterministic. The two subsystems that carry most
of the engineering have their own documents:

- [collision_system.md](collision_system.md): broadphase, contacts, solver,
  sleeping, and the MuJoCo engine behind the same interface;
- [replay_system.md](replay_system.md): state hashing, recordings,
  verification, keyframes and seeking.

About 16,800 lines of C++ in `src/` and `include/`, and 12,600 lines of tests
(577 doctest cases, plus over 40 end-to-end checks that run the program).

## The one rule

**The simulation never reads anything the presentation writes.** Rendering,
the panel, profiling, recording and export all read a frozen view of the
world after a step (`FrameSnapshot`, `WorldState`). None of them can change
it. That is why the same run gives the same state hash whether it runs:

- headless;
- in a window at 60 Hz;
- offscreen for a screenshot;
- frame by frame into a video;
- under a profiler.

That is also why a replay or an export can be checked bit for bit.

## Layers and targets

```mermaid
flowchart TB
  subgraph app["rubblesim (executable)"]
    main["main.cpp + CommandLine<br/>modes: window, headless, screenshot,<br/>video, benchmark, export, check-export"]
    App["Application<br/>frame loop, panel, camera, modes"]
  end
  subgraph core["rubblesim_core (static library, no window)"]
    sim["sim/<br/>World, Scenario, SceneBuilder, Generator,<br/>SpatialHash, Contact, Solver, Sleep,<br/>Occupancy, ContactGraph, RunMetrics"]
    physics["physics/<br/>PhysicsBackend: BoxBackend, MujocoBackend"]
    replay["replay/<br/>StateHash, Recording, Player,<br/>Keyframes, Timeline, Determinism"]
    rendering["rendering/<br/>Renderer, Batching, Shader, Mesh, Texture,<br/>DebugLines, Overlays, Sensor, Depth, IdMask"]
    profiling["profiling/<br/>FrameProfile, Benchmark, BenchmarkCsv"]
    export["export/<br/>FrameExport, Metadata, OutputLayout,<br/>ExportCheck, ExportStats"]
  end
  main --> App
  App --> sim & replay & rendering & profiling & export
  sim --> physics
  replay --> sim
  rendering --> sim
  export --> sim & rendering
  physics --> MuJoCo[(MuJoCo 4.1)]
  rendering --> GL[(OpenGL 3.3 via GLAD)]
  App --> GLFW[(GLFW + Dear ImGui)]
```

| Target | What it is | Depends on |
| --- | --- | --- |
| `rubblesim_core` | Everything that can be tested without a window: simulation, physics engines, replay, profiling, export and the CPU side of rendering | GLM, nlohmann/json, stb, MuJoCo, GLAD |
| `rubblesim` | The program: `main.cpp`, `CommandLine`, `Application`, the ImGui control panel, keyboard input | core, GLFW, Dear ImGui |
| `rubblesim_tests` | doctest unit and integration tests (577 cases) | core |
| `tests/check_*.py` | End-to-end checks that run the program (screenshots, exports, videos, scripts) | the built program |

CMake fetches every dependency at configure time (FetchContent), so a fresh
clone needs only a compiler, CMake and Python (for GLAD's generator).

### Directory map

| Directory | Responsibility |
| --- | --- |
| `sim/` | The world and its state; scenarios (JSON with comments) and how they are built into a world; random generation from a seed; bounds and the spatial hash; contacts, the impulse solver, sleeping and the support rule; the pusher; analysis (occupancy grid, contact graph, settling, metrics) |
| `physics/` | `PhysicsBackend` and its two engines. The box engine is our own; the MuJoCo engine builds an MJCF-equivalent model in code |
| `replay/` | FNV-1a state hash, run comparison, the recording format, playback as an input source, checkpoint verification, keyframes, seeking and scrubbing |
| `rendering/` | The OpenGL renderer (instanced batches, textures, a pixel-art downscale pass), the orbit camera, debug lines and overlays, the robot model and animation, the sensor camera, depth and object-id passes, images (PNG, 16-bit PNG, PPM) |
| `profiling/` | Frame-time history (the panel's graph), benchmark recording, CSV and summary (p50/p95/max), hardware description |
| `export/` | Per-frame files (poses and contacts JSON), metadata, the dataset folder layout, the export self-check and per-file costs |
| `app/` | `Application` (startup, modes, frame loop), the ImGui control panel, keyboard and mouse input, the built-in demo scene |

## The data at the centre

```text
Scenario (JSON)  --SceneBuilder-->  Scene { World, colours, textures, decals, warnings }
                                        |
World ----------------------------------+
  WorldState  (everything that changes: copyable, hashable)
    tick, objects[id], lastCommand, pusher, contacts (last step's, solved)
  PhysicsSettings, timestep              (fixed for the world's life)
  unique_ptr<PhysicsBackend> backend     (BoxBackend or MujocoBackend)

World::step(InputCommand)  -- the only way the state changes
World::frame() -> FrameSnapshot  -- a read-only view for one frame
```

- **Objects** are plain structs: shape (box, cylinder, sphere, capsule),
  transform (position, rotation quaternion, size), velocity and spin, mass,
  friction, restitution, static / kinematic / sleeping flags, and bounds.
  An object's id is its index in the vector. Ids are assigned in creation
  order and never reused.
- **`WorldState`** is one copyable struct, so a snapshot is a copy and
  restoring one is an assignment. The MuJoCo engine keeps extra solver
  state of its own; a full `World` copy clones that too (see
  [replay_system.md](replay_system.md)).
- **Scenarios** are data: arena, room looks, objects, seeded generation
  rules, the robot's scripted drive, cameras, the sensor, and the path to
  clear. Anything only drawn (textures, pictures, the pixel look) is
  ignored by the physics, and a test builds every demo with and without
  its looks to prove the worlds are byte-identical.

## One frame in the window

```text
Application::tick()
 1. poll events; keys and mouse -> camera, pause/step/reset, overlays, scrubbing
 2. FixedStepClock.advance(real frame time) -> N whole steps (2 at 60 Hz, at most 8)
 3. for each step:
       command = InputSource.commandFor(tick)       keyboard, script, takeover or replay
       World::step(command)                         timed: simulation, broadphase, contacts
       recording.addCommand / verifier.check(world) when recording / replaying
       keyframes.capture(world)                     when replaying
 4. snapshot = world.frame()
       floor map, trails, robot animation, metrics  (read the snapshot)
       debug lines for the overlays that are on
 5. Renderer::draw(drawList(snapshot), debug lines, camera)
       batched by mesh and texture: 5 instanced draw calls for 500 objects
       optional pixel look: draw small, scale up with square pixels
 6. ImGui panel on top; FrameProfile.record(frame, sections)
```

The fixed timestep (1/120 s) is the heart of it. Real frames take however
long they take; the clock turns real time into whole steps and carries
the remainder over. The simulation never sees wall-clock time.

### The other modes reuse the same pieces

| Mode | What runs |
| --- | --- |
| `--headless` | Steps only; prints the run's metrics and its final state hash |
| `--screenshot` | Steps N ticks, then `drawStill` into an offscreen framebuffer → PPM/PNG |
| `--video DIR` | Steps tick by tick; `drawStill` every 120/fps ticks → a PNG sequence ([replay video](study/lessons/P10.3-replay-video.md)) |
| `--benchmark` | Steps with or without drawing, timing every frame → CSV and p50/p95/max |
| `--export-frame` | Steps to each chosen tick and writes the scope's seven outputs; checks the folder |
| `--check-determinism` | Two worlds side by side, hash compared after every step |

`InputSource` is the seam that makes these modes interchangeable. The
frame loop asks "what is the command at tick *t*?" and never knows
whether a keyboard, a scenario's script, a person taking over that
script, or a recording answers.

## Determinism rules

The guarantee: **same binary, same machine, same scenario and commands →
identical state, bit for bit.** Matching across compilers, CPUs or debug
and optimised builds is not claimed.

| Rule | Why |
| --- | --- |
| No wall-clock time inside the simulation | Frames vary; steps don't |
| One seeded `std::mt19937`, converted to floats by our own function | Standard distributions differ between libraries |
| Pairs sorted by `(lower id, higher id)`; contacts solved in that order | Hash-map order and memory addresses must not matter |
| `-ffp-contract=off`, no `-ffast-math` | Fused multiply-add changes rounding |
| MuJoCo single-threaded, its whole `mjData` copied with the world | Its solver state shapes the next step |
| All changing state in `WorldState` | Snapshots, hashes and comparisons cover everything |

These are tested, not assumed:

- two worlds are stepped side by side and compared every tick;
- two separate processes are compared;
- every replay checks its recorded hashes as it plays;
- every example scenario is in the check.

## Rendering, briefly

- **Batching.** Objects are grouped by mesh and texture into instanced
  draws. At 500 objects that is 5 draw calls instead of 509, and 0.44 ms
  instead of 1.06 ms a frame, with byte-identical pictures.
- **Debug overlays.** Ten toggles: bounds and state, contacts and normals,
  the contact graph, velocities, trails, grid cells, ids, axes, occupancy,
  and the sensor frustum. Each overlay is a list of coloured line segments
  built from the snapshot, drawn after the scene with the depth test on.
- **Sensor passes.** An offscreen camera at its own resolution produces
  three images: colour, linear depth in millimetres (16-bit), and object
  ids (an `R32UI` pass, id + 1, 0 for nothing).
- **Pixel look.** The scene is drawn at 240 rows and scaled up with nearest
  filtering, to match the pixel-art textures. Exports and the sensor always
  draw at full resolution.

## Where to look next

| Question | Document |
| --- | --- |
| How do objects find and resolve contacts? | [collision_system.md](collision_system.md) |
| How does a run replay exactly, and how is that checked? | [replay_system.md](replay_system.md) |
| What was decided, and why? | [study/decisions.md](study/decisions.md) |
| How was each part built and tested? | [study/lessons/](study/lessons/) |
