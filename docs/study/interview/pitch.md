# Project pitch

Rewritten with the learner at the end of each phase. Practise saying these out
loud; an interviewer will interrupt, so each version should survive follow-ups.

*Last updated: end of Phase 3. Draft by Claude; make it your own when you study.*

## 30 seconds

RubbleSim is a real-time C++20 simulation of a robot pushing through rubble:
crates, planks and pipes that shift, jam and collapse. I wrote the physics
myself: a spatial-hash broadphase, box contacts, a sequential-impulse solver
with friction, warm starting, position correction and sleeping. It's
deterministic: the same scenario, seed and commands always give the same
result, and the core library runs headless and is covered by over 200 unit
tests, including tests that check the physics against textbook results.
Next I'm adding MuJoCo as a second engine, so everyday objects behave by shape:
balls and pipes roll, towers topple.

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

The pusher is a kinematic body with infinite mass, but it stops at walls and at
crates pinned against them. Because my engine doesn't simulate rotation, a
support heuristic slides boxes off edges their centre hangs past; for real
tipping and rolling I'm adding MuJoCo behind the same interface, after a trial
that checked it against textbook rolling results.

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
6. **Testing (1 min).** Over 230 tests: physics checked against textbook
   results, planted bugs to prove each test can fail, every "done when"
   turned into thresholds, invariants checked every tick.
7. **Next (30 s).** MuJoCo as a second engine for shape-aware objects
   (Phase 4), debug overlays to inspect contacts (Phase 5), state hashes and
   replay (Phase 6), scenarios (Phase 7), benchmarks (Phase 8), sensor-style
   maps (Phase 9).
