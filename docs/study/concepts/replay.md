# Replay: record the inputs, not the frames

Used by: P6.3 (recorder), P6.4 (player), P6.5 (verification), P6.6 to P6.9
(keyframes and scrubbing). Builds on [state-hashing.md](state-hashing.md)
and [simulation-loop.md](simulation-loop.md).

## The problem

You drove the robot into the doorway and the pile collapsed in an
interesting way. You want to watch it again, slowly, from another angle, with
the contact overlay on. Or a tester saw a crate pass through a wall and you
need to see exactly what happened.

## Two ways to record a run

| Way | What is saved | Size | Needs |
| --- | --- | --- | --- |
| **State recording** (like a video) | every object's state every tick | big: 30 objects × 60 bytes × 120 ticks/s ≈ 216 KB/s | nothing special |
| **Input recording** | the starting setup plus the command of every tick | tiny: a few bytes per tick, less with run-length encoding | a **deterministic** simulation |

RubbleSim is deterministic (P6.1, P6.2), so it records **inputs**: the
scenario, the seed, the engine, the timestep and the command of every tick.
Playing back means building the same world and feeding it the same commands;
determinism guarantees the same run. A 5-second doorway run is 6.6 KB, most of
it the scenario and the starting objects; the commands are 4 lines.

Games do the same: replays in strategy, racing and fighting games are input
recordings, which is why an old replay can break after a game patch (the
simulation changed, so the same inputs give a different game).

## What goes in the file

1. **What to build:** the whole scenario JSON (copied in, so the recording
   still works if the scenario file changes or is deleted) and the seed
   actually used (`--seed` can override the file's).
2. **How to step it:** the engine and the timestep.
3. **Who wrote it:** program version and build kind. Debug and optimised
   builds round floats differently (fused multiply-add), so a replay is only
   exact in the same kind of build: the player can warn.
4. **Where it started:** the initial state hash and each object's start. If
   building the scene ever changes (a new generator, a bug fix), the player
   can say "the scene builds differently now" instead of silently replaying
   something else.
5. **The commands:** one per tick.

### Run-length encoding

A key is held for many ticks, so consecutive commands are usually the same.
Store each command once with how many ticks it lasted:

```text
[0, -1, 60], [1, 0, 90], [0, -1, 90], [-1, 1, 360]   = 600 ticks in 4 entries
```

This is **run-length encoding** (RLE), the simplest compression: it wins
when values repeat in a row and costs a little when they don't (each entry
carries a count).

### Floats that read back exactly

A replay must start from the exact same bits. Writing `0.1F` as `0.1` and
reading it back as a float works, but not every decimal reads back to the
same float through every path. The safe rule used here:

- Widen the float to a `double` (exact: every float is a double).
- Write the double with the **shortest decimal that reads back to the same
  double** (nlohmann does this: it's the "round-trip" guarantee, 17
  significant digits at most).
- Read it as a double and narrow to float: the same double, so the same
  float.

That's why the file says `-0.05999999865889549` and not `-0.06`: it is the
float nearest to -0.06, written exactly. (Alternatives: hex floats such as
`0x1.eb851ep-5`, exact but unreadable; or the raw bits as integers.)

### A format that says what it is

```json
{ "format": "rubblesim-recording", "version": 1, ... }
```

- **`format`:** a reader given the wrong file (a scenario, say) says so
  instead of failing on a missing field.
- **`version`:** when the format changes, old files are recognised and
  refused (or converted) rather than misread.
- **Checks on read:** every field is looked up by name with a clear error;
  `ticks` must equal the commands' total (a truncated or hand-edited file
  is caught).

## When the recording happens

The app records the command of each tick **as it is stepped**, in the same
function that steps the world, so nothing can step without being recorded.
A reset (R) is a new run: the recording starts again from tick 0. The file
is written when the app closes or the headless run ends.

## Playing back (P6.4)

Playing a recording is building the world again and changing only **where
the commands come from**. The frame loop asks an `InputSource` for each
tick's command; the keyboard is one source, the demo drive another, and the
replay a third (`ReplayInput`). Nothing else in the loop knows it is a
replay. (This is why `InputSource` was an interface from Phase 2.)

- **Looking up a tick:** the runs are stored with where each ends (a
  running total: 60, 150, 240, 600). The run holding tick t is the first
  whose end is after t: a binary search (`std::upper_bound`), O(log runs),
  in any order, ready for jumping around the timeline later.
- **Before playing:** build the scene from the embedded scenario and seed,
  then compare it with the recorded start (hash, then object by object). If
  it differs, warn with the first object: "object 12 starts at ..., recorded
  at ...". Also warn about a different build kind or program version.
- **At the end:** pause on the last recorded tick rather than run on with no
  commands.

**The strongest test:** record a replay. If playback reproduces the run,
the new recording is byte-identical to the original. That checks every
command, every idle tick, the seed and the scenario in one comparison.

## Checking a replay as it plays (P6.5)

Determinism can break without anyone noticing: a different build, a changed
scene, a bug fixed in the solver. A replay would then quietly show a
different run. So the recorder also stores **checkpoints**: the state hash
after every 60th tick (half a second) and after the last tick. The player
hashes its own state on those ticks and compares.

- **Why not every tick?** Hashing every tick costs time, and the first
  mismatching checkpoint is at most 60 ticks after the first difference;
  P6.2's side-by-side check can then narrow it to the exact tick if needed.
  It's a trade-off: denser checkpoints, earlier detection, bigger files.
- **Report once:** after the first mismatch every later state differs too,
  so only the first is reported (with both hashes).
- **Versioning in practice:** adding checkpoints changed the file format, so
  the version went from 1 to 2. The reader still accepts version 1 files
  (nothing to check) and refuses anything newer than it knows.

Lockstep multiplayer games do exactly this: every few ticks each player
sends a hash, and a mismatch is reported as a desync with its tick.

## Keyframes: jumping without starting over (P6.6)

An input recording can only be played **forwards from the start**: to see
tick 5,000 you would simulate 5,000 ticks. Video players have the same
problem with compressed video, and solve it the same way: **keyframes**.

- Every N ticks (120 here, once a second), keep a complete snapshot.
- To reach tick t: take the latest keyframe at or before t, restore it, and
  simulate forwards. At most N − 1 ticks to simulate.
- **Trade-off:** smaller N, faster jumps, more memory. Measured: a box-engine
  doorway keyframe is about 6 KB; a MuJoCo one about 340 KB (MuJoCo's own
  data: its arena reserves 20 MB per copy but only the used part costs real
  memory). A 10-minute MuJoCo replay at one keyframe a second is about
  200 MB; long replays would need a cap (keep fewer, older ones).

**What "complete" means.** A keyframe must hold *everything* the next step
depends on. Our `WorldState` is all the box engine needs (its grid is
scratch space). MuJoCo keeps state of its own (`mjData`: warm-start
accelerations, solver state); restoring only our state into a MuJoCo world
continues close to, but not exactly like, the original. So a keyframe is a
copy of the whole `World`, which clones the engine too. This closed the
question left open in Phase 4.

This is the same idea as **checkpoint/restore** in long computations and
**rollback** in fighting-game netcode (keep recent states, rewind, re-simulate
with corrected inputs).

## Scrubbing: going anywhere on the timeline (P6.7)

**Scrubbing** means dragging along a timeline to any moment, forwards or
backwards, like a video player's progress bar. With keyframes it is:

1. Pick a starting point below the target: the latest keyframe at or before
   it, **or** the world as it is now if it's already between that keyframe
   and the target (a small step forwards shouldn't jump back to the
   keyframe and redo ticks).
2. If starting from the keyframe, **copy** it into the world (the keyframe
   stays for the next jump).
3. Step forwards with the replay's commands to the target, keeping any
   keyframes passed on the way (so the first trip forwards fills them in).

The result is bit-identical to playing straight from tick 0, because each
keyframe is an exact copy of the world at its tick and the steps after it
are the same deterministic steps. Measured on the doorway (debug build):
jumping back from tick 600 to 590 takes about 11 ms instead of about 70 ms
from the start, and the cost never exceeds about 120 ticks' worth.

## Testing it: properties, not examples (P6.9)

Example tests check chosen cases ("500 → 130 restores 120"). A **property
test** states something that must hold for *every* input and checks it on
many generated inputs:

> For any sequence of jumps, the state after each jump equals the state a
> straight play reaches at that tick.

The test plays the run straight once, keeping the hash at every tick (the
**oracle**: an answer computed a completely different, simpler way), then
makes hundreds of random jumps from a seeded generator and compares each
landing against it. Seeded, so a failure is repeatable: the failing jump's
number and target are printed. Varying the inputs that matter (engine,
scene, keyframe spacing from 1 to longer than the run) covers paths the
examples don't, such as "no keyframe but tick 0".

Libraries such as RapidCheck (C++) and Hypothesis (Python) also **shrink** a
failing input to the smallest one that still fails; ours is simple enough
not to need it.

## Scripted runs (P7.14)

A **scripted run** is a replay written by hand: the scenario file lists
the robot's moves in seconds (`"drive"`) and how long the run lasts
(`"run_seconds"`). Because the simulation is deterministic, the same script
gives the same run, so the demo and its numbers repeat exactly.

- **Headless:** `--headless` with no `--ticks` runs for `run_seconds` and
  prints the measurements.
- **In the window:** the robot follows the script, the run stops at
  `run_seconds` and prints **the same lines**, then pauses. The window
  steps the same fixed ticks (the fixed timestep from Phase 1), however
  fast it draws.
- **Taking over:** pressing an arrow key hands the robot to you for the
  rest of the run. It's for good: if the script took back control when you
  let go, it would continue from a world it never planned for. The window
  says the numbers won't match the script any more; R starts again.

One function builds the measurement lines for every mode, so "the same
numbers" is a property of the code, not of keeping three print-outs in
step. A check runs each scenario twice headless and once drawn and compares
every line.

## Exporting a frame's state (P9.7)

Recordings store **inputs**; exports store **state**, for tools that
don't run our simulator: a frame's poses and contacts as JSON, in the
fields the project scope lists.

- **Poses:** per object: id, shape, size, position, orientation (a unit
  quaternion, w x y z), linear and angular velocity, mass, friction,
  restitution, static / kinematic / sleeping, and its bounding box; plus
  which object is the robot.
- **Contacts:** per touching pair: the two ids (lower first), the contact
  point, the normal (from the first towards the second), relative
  velocity, penetration, and the impulse along the normal (its strength)
  and across it (friction).
- **Exact numbers.** A float is written as the shortest decimal that
  reads back to the same double (0.1F appears as 0.10000000149011612),
  so files from two identical runs are byte-identical and P9.11 can
  compare exports exactly. Rounding to "nice" decimals would lose that.
- **Ordered fields** (nlohmann's `ordered_json`): the keys come out in the
  order written, so the files read naturally and diff cleanly.
- **Versioned:** `"format": "rubblesim.poses", "version": 1`, the same
  habit as the recording format.

## How to say it in an interview

- **Robotics/simulation:** "Because the simulation is deterministic, a
  recording is the scenario, seed, timestep and the command per tick, a few
  KB, instead of the states. The file carries the initial state hash and the
  build kind so the player can tell when it can't reproduce the run."
- **Game engines:** "Input-based replay, like RTS and fighting-game
  replays: run-length-encoded commands, a versioned format, and the
  config embedded so content changes don't break old replays."
- **C++/systems:** "Floats are written as the shortest round-trip decimal
  of the widened double, so they read back bit-exact. The reader validates
  every field and checks the tick total, and errors carry the field name."
