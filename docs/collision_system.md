# Collision system

How RubbleSim finds which objects touch and makes them respond. There are
two engines behind one interface:

- **the box engine**, written for this project: axis-aligned boxes, a
  spatial-hash broadphase, a sequential-impulse solver with friction and
  warm starting, position correction, sleeping and a tipping stand-in;
- **MuJoCo 4.1**, for scenes that need true shapes and rotation: balls roll,
  towers tip, pipes wedge.

Each scenario picks one (`"physics": "box"` or `"mujoco"`). Both read and
write the same `WorldState` and report contacts in the same form. So the
debug views, contact graph, metrics, replay and export work unchanged on
either engine.

See [architecture.md](architecture.md) for where this sits in the program,
and [replay_system.md](replay_system.md) for how its determinism is checked.

## The interface

```cpp
class PhysicsBackend {                       // physics/PhysicsBackend.h
  virtual PhysicsEngine engine() const = 0;
  virtual void step(WorldState &state) = 0;  // one fixed timestep
  virtual Aabb boundsOf(const Object &) const = 0;
  virtual std::unique_ptr<PhysicsBackend> clone() const = 0;
  virtual const SpatialHash *broadphaseGrid() const;   // box engine only
  virtual std::optional<StepTimings> lastStepTimings() const;
};
```

`World::step(command)` does the same three things for every engine:

1. It sets the pusher's velocity and heading from the command.
2. It calls `backend->step(state)`.
3. It records the command and counts the tick.

The engine is chosen at run time from the scenario, through one virtual call
per step, which costs nothing measurable. MuJoCo never appears in a header
outside its own backend.

## Box engine

### One step

```text
BoxBackend::step(state)
 1. broadphase      spatial hash -> candidate pairs (sorted)
    narrowphase     AABB overlap -> Contact {normal, depth, point, relative velocity}
    wake            sleeping objects hit by something moving, or that lost support
 2. integrate v     gravity and damping on awake free objects
 3. pusher          remove the part of its velocity that drives into walls
                    (or into crates pinned against them)
    solve           sequential impulses, 8 passes, warm-started
 4. integrate x     move awake objects; back the pusher out of walls
 5. correct         push apart overlap beyond the 5 mm slop (40% a step);
                    slide boxes whose centre hangs past their support
 6. floor           lift anything below y = 0 back onto it
 7. sleep           objects slower than 5 cm/s for 0.5 s go to sleep
```

This is a velocity-level solver with semi-implicit Euler: velocities
change first, then positions move by the new velocities. Position errors
left over are fixed separately, without adding energy.

### Broadphase: a sorted spatial hash

Comparing every pair is n(n−1)/2 checks: 8 million at 4,000 objects. The
grid cuts that down:

1. Space is cut into cubes of `cell_size` (1 m by default, set per
   scenario). Each object is listed in every cell its bounds touch.
2. A cell's coordinates `floor(p / cellSize)` are packed into one 64-bit
   key, 21 bits per axis.
3. The `(key, object id)` entries are **sorted**, which puts each cell's
   objects next to each other. Objects are only compared within a cell's
   run.
4. Pairs are sorted and duplicates removed (two objects sharing several
   cells are found in each).
5. Objects that would fill more than 64 cells (the floor slab, long walls)
   stay out of the grid and are checked against everything directly: a
   few big objects cost less that way than thousands of entries.

**Why sort, not a hash map?** `std::unordered_map` iteration order depends
on the library and on memory addresses. Sorting gives the same pairs in
the same order on every run, which the solver needs (see "Determinism"
below). The grid is rebuilt every step, and the vectors are reused so no
memory is allocated after the first step.

**Measured:** 47× faster than brute force at 4,000 objects (0.8 ms against
39 ms).

**Tested against brute force:** `bruteForcePairs` checks every pair and is
simple enough to trust by reading. The grid must return *identical* output,
the same pairs in the same order, on:

- 300 seeded random scenes × 4 cell sizes;
- 100 scenes with objects on cell edges × 4 cell sizes;
- 15 generated doorway scenes driven at random, step by step.

### Narrowphase: AABB contacts

The box engine collides every shape as its axis-aligned bounding box:

- **Normal:** the axis of smallest overlap, the shortest way to push the
  two apart. It is along x, y or z, pointing from the lower id to the
  higher.
- **Penetration:** the overlap along that axis.
- **Point:** the centre of the overlap region.
- **Relative velocity:** second minus first, before the solve. It is
  negative along the normal when the two are closing.

A rotated box gets the AABB of its corners, which is larger than the box
itself. That is the main simplification: a turned plank is a fat box.
MuJoCo removes it.

### Solver: sequential impulses

For each contact in pair order, eight passes per step:

```text
vn   = (v2 - v1) · n                              closing speed along the normal
jn   = -(1 + e) vn / (1/m1 + 1/m2)                the impulse to stop (or bounce)
J    = max(J_old + jn, 0);  apply J - J_old       accumulate; contacts only push
vt   = tangential part of v2 - v1
jt   = -vt / (1/m1 + 1/m2), clamped to |jt| ≤ μ J    Coulomb friction
```

- **Bounce:** `e` is the higher restitution of the two, applied only above
  1 m/s. Otherwise resting objects would hop forever on the speed gravity
  gives them each step.
- **Mass:** static and kinematic objects have infinite mass (inverse 0),
  so walls and the blade never yield.
- **Warm starting:** a contact that existed last step (same pair, same
  normal) starts from last step's impulse. Stacks converge in a few
  passes instead of sinking slowly.
- **Friction:** the combined coefficient is `sqrt(μ1 μ2)`. The floor has
  its own friction (0.5).
- **Position correction:** overlap beyond the slop is reduced by 40 % a
  step by moving objects directly, shared by inverse mass. Velocities are
  untouched, so no energy is added (no "popping").

**Contact strength** is the total normal impulse of the step, in N·s. At
rest it is about weight × timestep; a hit is much larger. The contact
records, the debug arrows (length ∝ √impulse), the contact heat map and
the metrics all use this one number.

### The pusher

The robot's blade is **kinematic**: commands set its velocity, contacts
can't push it back, and it has infinite mass in the solver. Two rules keep
it honest:

- `unblockedPusherVelocity` removes any part of its velocity that would
  drive into a static object, or into a chain of objects that ends at one
  (a crate pinned against a wall). It slides along walls instead of
  crushing through.
- `keepPusherOutOfStatics` backs it out of any wall it still reached.

### Sleeping and support

- **Sleep.** An awake free object that stays under 5 cm/s for 0.5 s
  sleeps: it is not moved, not pulled by gravity and not pushed. It wakes
  when something moving faster hits it, or when it loses its support. A
  settled pile then costs almost nothing and cannot drift.
- **Support (a tipping stand-in).** Without rotation, a box hanging over
  an edge would balance forever. If an awake box's centre isn't over the
  area of its contacts below, it is slid off at 0.5 m/s until it falls. It
  leans on a side neighbour rather than being pushed into it.

### Box engine limits (measured, documented in the lessons)

- **No rotation:** a knocked tower drops straight down and ends 2.4 m high.
  In MuJoCo the same tower ends one crate high.
- **Every shape is its AABB:** balls slide instead of rolling, and turned
  planks are fat boxes.
- **Mass ratios beyond about 10:1** in a stack converge slowly. Tall
  towers ride along when pushed.

## MuJoCo engine

### One step

```text
MujocoBackend::step(state)
 1. build the model (first time, or when objects were added or changed)
 2. load the world into mjData if anything outside MuJoCo changed it
    (a snapshot restored, a velocity set by hand)
 3. set the pusher's motor targets from the command
 4. mj_step x 4  (1/480 s each, implicitfast integrator)
 5. copy back every moving body's position, rotation, velocity and spin
 6. gather MuJoCo's contacts into one Contact per pair (impulses summed
    over contact points and substeps; ground contacts left out)
 7. mark objects "asleep" by the box engine's rule (a report only)
```

### Decisions that matter

- **The model is built in code** (`mjSpec`) from the world state, with no
  MJCF files:
  - a ground plane;
  - statics as world geoms;
  - free objects as free-joint bodies;
  - one quarter turn about x, because MuJoCo is z-up and RubbleSim is
    y-up;
  - one size convention: full sizes in RubbleSim, half-sizes in MuJoCo.
- **The pusher is a 500 kg body on slide, slide and hinge joints**, driven
  by force-limited velocity servos (at most 2 g). A mocap body would drive
  through walls; a light blade would be pushed around by crates.
- **Four substeps per 120 Hz tick, implicitfast.** With one step per tick,
  18 of 90 random drives threw objects over the walls; with four, none
  did. If MuJoCo reports instability, the backend throws instead of letting
  MuJoCo silently reset the world.
- **Contacts stay critically damped** (MuJoCo's defaults). Restitution
  through the contact spring was unstable at 120 Hz, so bouncing stays a
  box-engine feature.
- **Contacts reported the box engine's way:**
  - one contact per pair per tick;
  - the point and normal weighted by push;
  - relative velocity from before the step;
  - pairs MuJoCo put to sleep keep their last contact.

  Metrics therefore mean the same on both engines.

### Copying a MuJoCo world

MuJoCo's `mjData` holds solver state, such as warm-start accelerations,
that shapes the next step. So a `World` copy clones the backend with its
`mjData`. The compiled model is read-only and shared. This is what makes
keyframes and seeking exact on MuJoCo (see
[replay_system.md](replay_system.md)).

## The two engines, compared

Same scenes, same metric definitions (P4.11, optimised build, Apple M4):

| | Box engine | MuJoCo |
| --- | --- | --- |
| Knocked tower: pile height at the end | 2.40 m (crates drop straight down) | 0.60 m (they tip and tumble) |
| Tower: furthest any crate went | 1.42 m | 3.30 m |
| Tower: settles after the hit | 1.5 s | 2.2 s |
| Doorway (5 seeds): settles after the hit | 1.8–2.3 s | 2.3–3.3 s (one 25 s) |
| Cost per tick, tower | 2 µs | 11 µs |
| Cost per tick, doorway | 3 µs | 38–135 µs |

MuJoCo is 5 to 40 times more expensive per tick. It is still far inside
the 8.3 ms budget of a 120 Hz step, and its motion is what the demo scenes
(stack collapse, pipe and plank jam, everyday objects) need.

## Determinism

The guarantee: same binary, same machine, same inputs gives bit-identical
state. For collisions that means:

- pairs sorted by (lower id, higher id), and contacts solved in that order
  on every pass;
- no hash-map iteration order, pointer value or allocation pattern affects
  a result;
- no fused multiply-add (`-ffp-contract=off`) and no `-ffast-math`;
- MuJoCo single-threaded, its state copied whole.

It is tested by stepping two worlds side by side, by running two
processes, and by every replay checking its recorded hashes as it plays.

## What the debug views show from here

The contact debug overlays read exactly the data above, from
`FrameSnapshot`:

| Overlay | Data |
| --- | --- |
| bounds | each object's bounds from `boundsOf`, coloured by state (awake, asleep, static, pusher) |
| contacts | each `Contact`'s point and normal, the arrow's length ∝ √impulse |
| graph | the contact graph's edges between object centres (union-find groups) |
| velocity | each awake object's velocity, 0.5 s of travel |
| grid | the spatial hash's occupied cells last step (box engine) |

## Tests

| Area | Examples |
| --- | --- |
| Broadphase | Identical to brute force on 400 seeded scenes × 4 cell sizes and in driven doorways; cell boundaries, negative coordinates and far-away objects; the floor slab kept out of the grid but still found; "the cell size changes the speed, never the answer" |
| Contacts | The normal along the smallest overlap, towards the second object; swapping the pair flips it; touching gives zero penetration; moving by the penetration along the normal separates them |
| Solver | Momentum is conserved; restitution sets the separating speed; slow hits don't bounce; impulse is shared by inverse mass; contacts push but never pull; with warm starting a stack holds itself up; solved in sorted pair order |
| Records | A resting box presses with its weight each step; strength grows with mass and speed; a bounce is a stronger hit than a dead stop |
| Stability | A 5-box stack stands still for 10 s without jitter; a hit stack comes down; a pushed scene falls asleep; nothing leaves the arena however the pusher drives |
| MuJoCo | A ball falls as gravity says; a sliding ball rolls at 5/7 of its speed (the textbook result); a tilted crate lands flat; walls and pinned crates stop the pusher; the same run twice is byte-identical; a copied world carries on exactly |
| Engines compared | Both knock the tower down and settle; only MuJoCo's crates tumble all the way down |
