# Project pitch

Rewritten with the learner at the end of each phase. Practise saying these out
loud; an interviewer will interrupt, so each version should survive follow-ups.

*Last updated: end of Phase 10 (the project is finished). Draft by Claude;
make it your own when you study.*

## 30 seconds

RubbleSim is a real-time C++20 simulation of a robot pushing through rubble:
crates, planks and pipes that shift, jam and collapse. I wrote the physics
myself: a spatial-hash broadphase, box contacts, a sequential-impulse solver
with friction, warm starting, position correction and sleeping. It's
deterministic: the same scenario, seed and commands always give the same
result, and the core library runs headless and is covered by 577 unit
tests, including tests that check the physics against textbook results.
Then I added MuJoCo behind the same interface, so everyday objects behave by
shape: balls and pipes roll, towers topple, and I measured the difference
between the two engines on the same scenes. Every contact, velocity and grid
cell can be drawn on screen and inspected while paused, with a timing panel
showing what each part of a step costs. Any run can be recorded as a few KB
of inputs and replayed bit for bit, with a timeline to scrub back and forth.
On top of that sit four scripted scenarios (a blocked doorway, a domino
collapse, a narrow corridor and a pipe-and-plank jam) scored the way a
robot would be: an occupancy grid of the floor gives "path cleared",
plus settling time, contact counts and how far things moved, identical
every run, headless or in the window, in a pixel-art room with a walking
robot.

Measured honestly: 500 objects simulate in 0.04 ms a step and draw in
0.44 ms a frame in Release, after profiling showed draw calls were 96% of
the frame and instanced rendering cut them from 509 to 5. And it produces
data: a simulated camera exports RGB, depth in millimetres, object-ID
masks, occupancy and contact heatmaps, poses and contacts as JSON, with
camera intrinsics and the replay that regenerates them byte for byte;
every export validates itself. It ships with a 74-second demo video made
from saved runs by one command, a technical report whose numbers are
checked against the measurements by a test, an honest limitations page,
and CI that builds and tests it on Linux and macOS.

## 2 minutes

RubbleSim simulates a robot pushing through rubble. The core library holds the
simulation with no graphics, so it's unit tested and runs headless; the app
adds the window, renderer and an ImGui panel, and only ever reads a snapshot of
the world.

The world changes only in `step(command)`, one fixed 1/120 s tick. Each step
finds candidate pairs with a spatial hash grid, turns overlaps into contacts
(the axis of least penetration gives the normal), and solves them with
sequential impulses: eight passes over the contacts in a fixed order, with
restitution, Coulomb friction and warm starting from last step's impulses.
Warm starting is what made stacks stable: I measured a five-box stack sinking
70 cm in ten seconds without it and under 2 mm with it. Leftover overlap is
removed by moving positions, not velocities, so nothing pops apart, and objects
that stay still fall asleep.

My engine has no rotation, so towers drop straight rather than tip. For real
shapes I added MuJoCo behind a `PhysicsBackend` interface: the model is built
in code from my scenario files, MuJoCo steps four times per tick, and results
are copied back into my state, with contacts and sleep reported the same way
as my engine's, so the debug views and metrics don't care which engine ran.
The robot became a body with force-limited motors, because a teleported
blade drove through walls. Measured on the same tower: my engine's pile ends
2.4 m high, MuJoCo's one crate high, at 5 to 40 times the cost per tick.

To see why anything happened, there are eight switchable debug overlays:
bounds coloured by sleep state, contact points with normal arrows scaled by
impulse, velocities, the grid's cells, links between touching objects with
a contact table, object ids and trails. A timing panel times the broadphase
and contact phases inside the step, next to candidate and contact counts.
None of it touches the simulation: it all reads a snapshot, and timings are
write-only, so replays stay exact.

Because it's deterministic, a run is recorded as its inputs: the scenario,
seed and one command per tick, run-length encoded, plus a 64-bit state hash
every half second. Playback swaps the keyboard for the file and checks
those hashes as it goes, so a different build or a changed scene is caught
at the tick it diverges. Full world snapshots every second, engine state
included, let the timeline jump anywhere: restore the nearest one and
re-simulate at most 119 ticks. A property test makes hundreds of random
jumps on both engines and each lands on exactly the straight run's state.

Phase 7 turned it into something you can score. The floor is rasterized
into a 10 cm occupancy grid each run: free, occupied, robot, or cleared
(blocked at the start, free now). Each scenario names a path to clear and a
drive script in its file, and reports the path's clearance over time,
settling time measured from velocities (so both engines agree), peak
contact pairs, displacement and contact-graph density. One function prints
those lines for every mode, and a check runs each scenario twice headless
and once drawn and compares every number. Two honest findings: the doorway
script clears 100% but is open-loop, so moving one step by a tick can leave
a pipe wedged (closed-loop control is the fix); and contact-rich piles are
chaotic, so settling times are reported with the exact inputs. Visually,
everything is drawn at 240 rows into an offscreen framebuffer and scaled up
with nearest filtering, so 3D shapes match the pixel-art sprites.

Phase 8 measured it properly: four benchmark scenes (50 to 500 objects,
equally crowded), a benchmark mode that steps once per frame, drops a
warm-up, draws offscreen and waits for the GPU, a CSV of every frame and a
summary with p50, p95 and max (percentiles checked against Python, and a
sanitizer build that caught an out-of-bounds read the normal tests missed).
In Release the simulation was tiny and drawing was 96% of every frame,
growing with draw calls; a sampling profile put two-thirds of the time in
the driver's draw call. Instanced rendering cut 509 calls to 5 and the
500-object frame from 1.06 to 0.44 ms, with screenshots byte-identical. One
script reruns everything and regenerates the README table, and a test
checks they match.

Phase 9 made it a data generator. A sensor camera defined in the
scenario renders offscreen; depth is linearised from the depth buffer and
saved as 16-bit PNG in millimetres (our own PNG writer: stb only does 8
bits), and a second integer render pass with flat-shaded ids gives the
instance mask. Poses and contacts are JSON with exact floats; metadata
carries pinhole intrinsics, checked by projecting every pose into the
mask. `--export-frame` writes the scope's folder layout, named by tick,
with the recording and per-tick timings, and replaying that recording
reproduces every file byte for byte. Exports check themselves: schema,
then cross-file consistency such as every mask id existing in the pose
file, proven by corrupting copies seven ways. In the app, the sensor's
frustum and a live view of each output show exactly what an export will
save.

Phase 10 packaged it. The demo video is filmed from recordings, picture
by picture at fixed ticks, so every frame is the real simulation and can
be re-made with one command. The README, results and technical report
quote numbers that are generated from saved CSVs, and a test fails if any
document drifts from its data or names an option the program doesn't
have. The first Linux build (in Docker, before pushing) found a missing
include, a GCC-only warning, and something more interesting: my "jam
settles at 13.4 s" was a lucky quiet moment at the end of the run. Over
longer runs a pipe keeps rocking on the heap, because MuJoCo's contacts
are soft. So the table now says "still moving at 18 s", and the
limitations page names the fix.

I test performance and correctness separately: the grid finds pairs 47 times
faster than brute force at 4,000 objects, and it is checked against the brute
force on thousands of random and constructed scenes to give exactly the same
pairs.

## 10 minutes

Structure it as the life of one step, then the trade-offs. Have the numbers
ready.

1. **Goal and constraints (1 min).** A rubble-pushing scenario for robotics:
   many similar objects, a robot blade, and results that must replay exactly.
   So: fixed timestep, plain-data state, sorted everything, no rotation in V1,
   boxes as the collision shape.
2. **Broadphase (2 min).** Brute force is O(n²): 39 ms at 4,000 objects.
   Uniform grid, cell coordinates packed into 64-bit keys, (key, id) entries
   sorted so each cell is a run, pairs de-duplicated by sorting. Large objects
   like the floor are kept out and tested directly. 0.8 ms at 4,000. Why sort
   rather than a hash map: deterministic, cache-friendly, no allocation per
   cell. Tested by differential testing against brute force; one bug only the
   cell-edge scenes caught.
3. **Narrowphase (1 min).** AABB overlap; normal from the minimum push-out
   axis (push-out distance, not overlap width, which a property test caught);
   contact point at the centre of the overlap.
4. **Solver (3 min).** Impulse J = (target − v_rel) / (1/m_a + 1/m_b),
   accumulated per contact and clamped at zero; restitution with a 1 m/s
   threshold; Coulomb friction as a clamped tangential impulse (stopping
   distance and the slope test match v²/2μg and tan θ); warm starting (70 cm vs
   1.6 mm). Position correction by projection with a 5 mm slop and 40% rate,
   versus Baumgarte. Known limit: mass ratios past ~10:1 soften stacks.
5. **Rest and robots (1.5 min).** Sleeping after 0.5 s below 5 cm/s, waking
   on a moving contact or lost support; found and fixed an ordering bug where
   gravity woke resting neighbours. The pusher is infinite mass but blocked by
   walls and pinned crates through a search of the contact graph. The support
   heuristic stands in for rotation; towers drop straight rather than tip.
6. **Testing (1 min).** Over 310 tests: physics checked against textbook
   results, planted bugs to prove each test can fail, every "done when"
   turned into thresholds, invariants checked every tick.
7. **A real engine (2 min).** MuJoCo behind the same interface: model
   built with `mjSpec` from the scenario (axis change y-up to z-up, sizes to
   half-sizes); a motor-driven robot (mocap drove through walls); 4 substeps
   and implicitfast after a stress test threw objects over walls 18 times
   in 90; results read from qpos (xpos lags a step); contacts summed into one
   impulse per pair. Checked against textbook rolling (5/7, 2/3, rolling
   friction within 4%). Tower: 2.4 m vs one crate high.
8. **Seeing and measuring (1.5 min).** Batched debug lines in two layers
   (depth-tested, and on-top for contacts inside objects), one draw call
   each; arrows scaled by the square root of the impulse; touching groups
   by union-find; ids projected to the screen on the CPU; trails kept in
   the app, not the state. Every overlay is checked by an offscreen
   screenshot and pixel tests, proven with planted bugs. RAII scoped timers
   and a 240-frame ring buffer for the timing panel; frame time in ms with
   the worst frame, because averages hide hitches.
9. **Replay (1.5 min).** FNV-1a over the exact float bits of the changing
   state, field by field, little-endian, pinned by an independent Python
   version. Determinism checked side by side every tick and across
   processes (ASLR). Recordings are inputs, versioned JSON, exact floats via
   shortest round-trip doubles, checkpoints every 60 ticks; playback is just
   another `InputSource`. Keyframes are whole-`World` copies, because
   MuJoCo's `mjData` holds warm-start state a `WorldState` restore loses
   (measured). Seek: nearest keyframe or carry on, then re-simulate;
   property-tested against straight play. Strongest single test: re-record
   a replay and diff the file byte for byte.
10. **Scenarios and scoring (1.5 min).** Occupancy grid by cell-centre
   sampling with half-open edges; "cleared" against a baseline; the path's
   free and cleared shares sampled every 0.25 s, so shift, clear and jam
   look different; the longest flat stretch finds the jam. Settling from
   velocity thresholds with a 0.5 s hold; contact pairs deduplicated;
   graph density among free objects. Scenario drives are data (seconds to
   ticks with rounding, not truncation: 2.6F × 120 is 311.99); a takeover
   input hands control to the keyboard for good. Open-loop scripts are
   repeatable, not robust: shown by perturbing one step.
11. **Look (30 s).** Pixel-art textures and a tiled room; a walking robot
   whose pose is derived from the blade's motion with frame-rate-independent
   exponential easing, never fed back into the simulation; render to a
   240-row FBO, blit up with GL_NEAREST.
12. **Benchmarks (1.5 min).** Constant-crowding scenes; one tick per frame,
   warm-up dropped, offscreen with glFinish, only `world.step` timed; CSV
   per frame with context per row; type-7 percentiles and fps from total
   time; Release, 3 runs, medians. Debug was 16× slower: never quote it.
   Profile → 64% in glDrawElements → instancing (divisor-1 attributes,
   orphaned buffer) → 509 → 5 calls, 2.4× → bit-identical output.
13. **Sensor data (1.5 min).** Sensor = a camera spec in the scenario,
   rendered offscreen at its own resolution; rows flipped (GL is
   bottom-up). Depth: d = 2nf / (f + n − ndc(f − n)), along the optical
   axis, mm in 16-bit PNG (chunks, CRC-32, "up" filter, ~30× smaller than
   raw). IDs: R32UI target, `flat uint`, `glVertexAttribIPointer`, id + 1
   so 0 is background. Intrinsics fy = (H/2)/tan(fov/2), validated by
   projecting poses into the mask (21 of 23 hit; 2 occluded). Layout by
   tick; regenerated from its own replay byte for byte; validated on
   write; PNG compression dominates export time (~22 ms a frame).
14. **Packaging and honesty (1 min).** Video from recordings at fixed
   ticks (no screen capture, nothing dropped), joined without
   re-encoding. Documents with generated tables and checked numbers.
   MIT license. CI on Linux and macOS without the GPU checks, tested in
   Docker first: a missing include, a GCC warning, and a settling result
   that was luck, now reported as "still moving". A clean-clone check
   runs every README command.
15. **Next (30 s).** A closed-loop robot planning from the exported floor
   map; rotation and oriented boxes in my engine; sensor noise; a ROS 2
   bridge; MuJoCo no-slip passes so piles stop creeping.
