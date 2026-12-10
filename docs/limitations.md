# Limitations

RubbleSim is meant to be **simple but honest**. This page lists what it
simplifies, what it gets wrong, and what it doesn't attempt, with numbers
where they were measured. Each item says where the evidence is, and what
would fix it.

The measured results are in [results.md](results.md). How the parts work
is in [architecture.md](architecture.md),
[collision_system.md](collision_system.md) and
[replay_system.md](replay_system.md).

## Physics: our box engine

The box engine is written for this project and kept small enough to
explain line by line. Scenes that need real shapes use MuJoCo instead
(below).

| Limitation | Effect, measured | Evidence | Fix |
| --- | --- | --- | --- |
| **No rotation.** Objects never turn; angular velocity is zeroed each step | A knocked 5-crate tower drops straight down and ends 2.4 m high. On MuJoCo the same tower tips and ends one crate (0.6 m) high | Lesson P4.11; test "Only MuJoCo's crates tumble all the way down" | Use MuJoCo for such scenes (done), or add inertia, angular impulses and oriented contacts |
| **Every shape collides as its axis-aligned box.** A turned box gets the box around its corners | Balls slide instead of rolling. A plank turned 45° is a fat square. The blade turned 45° covers 1.2% of the floor map instead of 0.3% | Lessons P3.4, P7.1 | Oriented boxes (SAT) and round shapes, or MuJoCo |
| **One contact point per pair**, at the overlap's centre | No torque from off-centre contacts (no rotation to receive it anyway) | Collision system document | A contact manifold of up to 4 points, with rotation |
| **Heavy objects on light ones go soft.** Sequential impulses pass weight down one contact at a time, with 8 passes | Settles within the 5 mm slop up to 30:1; at 100:1 the top crate sinks 30 mm and still moves at 0.055 m/s after 1 s. Tested and claimed up to 10:1 | Lesson P3.14 | More passes, shock propagation, or a direct solver |
| **No bounce below 1 m/s** | Slow hits stop dead whatever the restitution (on purpose: resting objects would otherwise hop) | Lesson P3.5; test "Slow hits don't bounce" | Tune the threshold per scene |
| **Sleep freezes slow motion.** Under 5 cm/s for 0.5 s means asleep | A real creep slower than 5 cm/s is stopped | Lesson P3.9 | Lower the threshold, at the cost of later settling |
| **Tipping is faked.** A box whose centre hangs past its support is slid off at 0.5 m/s | Things fall off edges, but slide rather than tip | Lesson P3.10 | Rotation |
| **The blade is kinematic.** Infinite mass: nothing slows it, except walls and crates pinned against walls | It never strains or stalls against a heavy pile | Lessons P2.6, P3.8 | MuJoCo's force-limited blade (done for MuJoCo scenes) |
| **Position correction moves objects without speed** | An object could in principle fall asleep still overlapping. Measured: every overlap is within 5 mm before anything sleeps | Lessons P3.6, P3.9 | Split impulses or a position solver |

## Physics: MuJoCo scenes

| Limitation | Effect, measured | Evidence | Fix |
| --- | --- | --- | --- |
| **No bounce.** Contacts are critically damped whatever the restitution | A ball doesn't bounce. Bounce through the contact spring was unstable at 120 Hz (50× too fast at restitution 0.9) | Decision D44 | More substeps for bouncy scenes, or impulse-based restitution |
| **Slower and more variable settling.** Rolling and rocking are real motions | Pipes roll on: one doorway seed took 25 s, another didn't settle in 30 s. In a Linux build, an upright barrel rocked against a wall for 153 s before resting | Lesson P4.11; CI check (P10.9) | Rolling friction per material; longer runs |
| **Pieces on a wedged heap creep.** MuJoCo's contacts are soft, so a pipe resting on the jam's heap rocks slowly and keeps waking | The pipe and plank jam is still moving at the end of its 18 s run (optimised build); it last came to rest at 29 s in a 30 s run and 50 s in a 60 s one. The debug build settles at 13 s | [results.md](results.md); decision D111 | MuJoCo's no-slip solver passes, stiffer contacts, or a sleep threshold on spin |
| **Costs much more per tick** | 160–480 µs a tick on its scenes, against 3–4 µs for ours on theirs. On the same scenes: 5× on the tower, 13–45× on the doorway. Still under 7% of a 120 Hz tick | Lesson P4.11; [results.md](results.md) | None needed at this size |
| **Four substeps per tick are required** | With one, 18 of 90 random drives threw objects over the walls | Decision D46 | (Kept at four) |
| **Keyframes are large** | About 340 KB per second of replay, kept in memory | Decision D65 | Thin old keyframes, or keep them on disk |

## Determinism

| Limitation | Effect | Evidence | Fix |
| --- | --- | --- | --- |
| **Same binary, same machine only.** Not across compilers, CPUs, or debug and optimised builds | One doorway run settled in 4.9 s in a debug build and 21 s in an optimised one. A recording notes its build, and the player warns | Lesson P4.8; decision D62 | Fixed-point maths, or an engine deterministic across platforms (Jolt) |
| **Chaos amplifies tiny changes** | Moving one step of the doorway's scripted drive by a single tick can leave a pipe wedged (70–80% clear instead of 100%) | Lesson P7.11 | A closed-loop drive that reacts to the world |

## The robot and the scenarios

- **The robot is a blade, not a robot.** No wheels, arm or motor model.
  The body is drawn and animated around the blade for looks only.
- **Scripted drives are open loop.** They don't look at the world; there
  is no planner, perception or feedback. A person can take over with the
  keyboard at any time.
- **Scenes are hand-made or generated from a seed by rejection sampling.**
  The generator can't stack pieces, so the jam's heap is listed by hand
  (lesson P7.16).
- **"Path cleared" is measured on a 10 cm floor grid from each object's
  bounds**, so turned objects count as bigger than they are.

## Sensors and rendering

- **The sensor is ideal.** The camera picture, depth and object ids are
  exact: no noise, lens distortion, motion blur, exposure or missing
  returns. Depth is perfect to the millimetre it is stored in.
- **The look is deliberately simple.** Retro pixel-art textures and a
  single light. No shadows, reflections or physically based materials.
  Not meant for training perception models that must transfer to real
  cameras.
- **The live sensor window updates 10 times a second**, not every frame,
  to keep the main view smooth (decision D101).

## Measurement

- **One machine.** Every number is from one Apple M4 laptop. Other
  hardware will differ, so the benchmark script records the machine.
- **The performance table uses the box engine.** MuJoCo on the same
  scenes was measured once and is described in prose, not in the
  generated table.
- **Drawn frames are rendered offscreen** at 1280 × 720 and timed until
  the GPU finishes. A real window adds presenting the frame and vertical
  sync.
- **Export times include PNG encoding**, which dominates. They are
  medians over 10 frames of one scene.

## Out of scope (by design)

Following the project scope, these were never attempted:

- deformable objects, fluids, granular material (sand, gravel) and
  fracture (things breaking);
- SLAM, path planning and robot learning (neural networks,
  reinforcement learning);
- ROS 2 integration;
- photorealistic rendering and calibrated sensor models;
- physically perfect simulation. The box engine is a teaching-sized
  approximation, and MuJoCo is used where realism matters.

## Future improvements

The most valuable next steps, in order:

1. **A closed-loop robot.** Drive from the exported occupancy map with a
   simple planner, so a jam is detected and the approach changes.
2. **Oriented boxes and rotation in our engine**, to close the gap with
   MuJoCo while keeping a solver that can be explained line by line.
3. **Sensor noise models** (depth noise, dropouts, camera blur), so
   exports can train perception.
4. **A ROS 2 bridge**, publishing the sensor images and the floor map.
5. **Cross-platform determinism checks in CI** (Linux and macOS), to
   measure exactly where the guarantee stops.
