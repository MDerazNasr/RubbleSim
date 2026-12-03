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

Go phase by phase, in plan order:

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
  Phase 5 adds state hashes and replay files.

