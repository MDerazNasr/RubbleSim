# Phase 6 quiz: deterministic replay

Model answers follow each question. Write your own answer under "You:" and
mark it confident or shaky.

## P6.1 State hash

**Q6.1a** What is a hash function, and what does "collision" mean?

> A function that turns any amount of data into a fixed-size number; the
> same input always gives the same output. A collision is two different
> inputs with the same output; with 64 bits it happens by chance about once
> in 2⁶⁴ comparisons.

You:

**Q6.1b** Write FNV-1a's loop from memory. What does each operation do?

> `hash = offset_basis; for each byte: hash ^= byte; hash *= prime;`
> XOR mixes the byte into the low bits; multiplying by the prime spreads
> them to every higher bit (wrapping modulo 2⁶⁴).

You:

**Q6.1c** *Interview:* Why does the hash use `uint64_t` and not `int64_t`?

> Unsigned overflow wraps modulo 2⁶⁴ by definition, which is what the
> multiply needs. Signed overflow is undefined behaviour: the compiler may
> assume it never happens and optimise accordingly.

You:

**Q6.1d** *Interview:* Why hash a float's bits rather than its value, and
how do you get the bits legally in C++?

> Determinism means bit-identical; rounding hides one-ulp differences that
> chaos grows into different outcomes. Casting the value to an integer
> merges values (0.25 and 0.5 both become 0). `std::bit_cast<uint32_t>(f)`
> (or `memcpy`) reads the bits; `*reinterpret_cast<uint32_t*>(&f)` breaks
> strict aliasing.

You:

**Q6.1e** `0.0F == -0.0F` is true. Do they hash the same? Is that right?

> No: the sign bit differs. Right for us: the runs did different arithmetic
> and later results can differ (1/0.0 is +∞, 1/-0.0 is −∞).

You:

**Q6.1f** *Interview:* Why feed numbers byte by byte with shifts instead of
hashing their memory?

> Byte order (endianness) differs between machines; shifts fix the order
> (least significant first), so the same state hashes the same everywhere.

You:

**Q6.1g** *Interview:* Why not hash the `Object` struct's raw bytes?

> Padding bytes hold leftover memory, so equal objects can differ; layout is
> compiler-specific; and it would include constants and derived values.

You:

**Q6.1h** Which object fields are hashed, which are not, and why?

> Hashed: id, position, rotation, velocity, angular velocity, sleep flag,
> rest timer (all change, all decide the future). Not: shape, scale, mass,
> friction, restitution, rolling friction, static/kinematic (constants), and
> bounds (computed from the transform).

You:

**Q6.1i** Why are the contacts' impulses in the hash but not their points?

> The next step's solver starts from last step's impulses (warm starting),
> so they change the future. Points, normals and depths are found again from
> the positions each step.

You:

**Q6.1j** Why hash the number of objects and contacts before the lists?

> So the byte stream is unambiguous: without counts, different lists could
> line up into the same bytes.

You:

**Q6.1k** *Interview:* Why not `std::hash`?

> Its results aren't specified by the standard and differ between library
> implementations; a replay file must verify on any machine.

You:

**Q6.1l** The known-state test pins `08395efd163f3da5`. How do you know
that number is right and not just whatever the code printed?

> It was computed independently by a separate Python implementation
> (`struct.pack` for the bits) from the same hand-built state. The test
> then pins the definition: replay files store hashes, so changing the hash
> must be deliberate.

You:

**Q6.1m** *Interview:* Your debug and release builds give different hashes
for the same run. Bug?

> Not necessarily: an optimised build may fuse multiply-adds (one rounding
> instead of two) or reorder float operations, changing last bits. Replays
> are verified against the build that recorded them. (Different
> results within one build *would* be a bug.)

You:

## P6.2 Determinism test

**Q6.2a** How does `compareRuns` find the first tick where two runs differ?

> It steps both worlds with the same command each tick and compares their
> state hashes before the first step and after every step; at the first
> mismatch it stops and asks `firstDifference` which field differs.

You:

**Q6.2b** Why compare before the first step too?

> Building the world must be deterministic as well (seeded generation,
> placement). A difference there would otherwise be reported one tick late,
> as if the first step caused it.

You:

**Q6.2c** Why does the check build the scene twice from the scenario
instead of copying one world?

> A copy is identical by construction; it can't catch nondeterminism in
> building the scene. Two separate builds test the whole path from file to
> world.

You:

**Q6.2d** *Interview:* Two runs in one process agree. Why also compare two
separate processes?

> Separate processes get different memory addresses (ASLR) and a fresh
> allocator. Bugs that depend on addresses (sorting by pointer, iterating a
> hash set of pointers) or on uninitialised memory can agree inside one
> process and differ between two.

You:

**Q6.2e** A crate is heavier in one of two worlds. On which tick do they
first differ, and why not tick 0?

> When it first touches something (lands). Mass isn't part of the state
> hash, and in free fall every mass accelerates the same, so the states are
> bit-identical until a contact shares impulse by mass.

You:

**Q6.2f** Why print floats with 9 significant digits in the report?

> 9 digits are enough to tell any two different floats apart; with 6, a
> one-ulp difference would print as two identical numbers.

You:

**Q6.2g** *Interview:* Name three ways a simulation stops being
deterministic, and how this check would show each.

> Hidden global state (a static counter shared by both worlds: in-process
> check, diverges mid-run); memory addresses influencing results (cross-
> process check, or in-process when the two worlds sit at different
> addresses); uninitialised memory; unordered iteration; threads; time or
> unseeded randomness. Each shows as a first differing tick and field.

You:

**Q6.2h** Why report the lowest-numbered object that differs?

> The difference spreads through contacts each tick; at the first
> differing tick usually one object (or a touching pair) differs. Reporting
> in a fixed order (hash order) makes the report repeatable and points at
> where it started.

You:

## P6.3 Recorder

**Q6.3a** *Interview:* Why record the commands rather than every object's
state each tick? What does that depend on?

> Commands are a few bytes per tick (less with run-length encoding); states
> are every object every tick. It depends on determinism: the same setup
> and commands must give the same run.

You:

**Q6.3b** What is in a RubbleSim recording, and why each part?

> Format and version (recognise the file, refuse other versions); program
> and build kind (debug and optimised round differently); the scenario
> JSON copied in (works if the file changes); the seed used; engine and
> timestep; the initial hash and object starts (detect a scene that now
> builds differently); the commands per tick.

You:

**Q6.3c** What is run-length encoding, and when does it help?

> Storing each value once with how many times it repeats in a row. It
> helps when values repeat consecutively (held keys); it costs a little
> when every value differs.

You:

**Q6.3d** *Interview:* How do you write a float to text so it reads back
to exactly the same bits?

> Widen to double (exact), write the shortest decimal that round-trips the
> double (at most 17 significant digits), read as double and narrow back.
> Or use hex floats or the raw bits.

You:

**Q6.3e** Why does the file have a "format" name and a "version"?

> So a reader can tell a recording from another JSON file and refuse a
> format it doesn't understand, instead of misreading it.

You:

**Q6.3f** Why copy the scenario into the recording instead of storing its
path?

> The file may change or be deleted; the recording must replay the run that
> actually happened.

You:

**Q6.3g** Where exactly is the command recorded, and why there?

> In `timedStep`, right before `world.step(command)`: the one place every
> step goes through, so nothing can step without being recorded.

You:

**Q6.3h** What happens to the recording when you press R?

> Reset is a new run: the recording starts again from tick 0 with the
> rebuilt world.

You:

## P6.4 Player

**Q6.4a** What had to change in the frame loop to play a recording?

> Only where the commands come from: a `ReplayInput` replaces the keyboard
> as the `InputSource`. The loop, the world and the renderer are unchanged.

You:

**Q6.4b** How does `ReplayInput` find tick t's command, and how fast is it?

> It keeps each run's end tick as a running total and binary-searches for
> the first end after t (`std::upper_bound`): O(log number of runs), for any
> tick in any order.

You:

**Q6.4c** What does the player check before playing, and why?

> That the rebuilt world starts as recorded (state hash; if not, the first
> object that differs), the timestep, the build kind and the program
> version. Otherwise a replay could silently show a different run.

You:

**Q6.4d** *Interview:* What's the strongest automatic test of a replay
system you can think of?

> Record a replay: if playback is faithful, the new file is byte-identical
> to the original. Plus: the replay's final state hash equals the original
> run's.

You:

**Q6.4e** The test runs were all driven by the demo drive. Why was a
hand-made recording with standing-still ticks needed?

> A player that ignored the file and used the demo drive would reproduce
> those runs perfectly and pass. Different commands (and idle ticks) in a
> hand-made file prove the commands come from the file.

You:

**Q6.4f** What happens when the replay reaches its last tick in the
window?

> It pauses there instead of running on without commands; the panel shows
> "replay N / N".

You:

## P6.5 Replay verification

**Q6.5a** What is a checkpoint, and when is one stored?

> The state hash after a tick. The recorder keeps one after every 60th
> tick and after the last tick of the run.

You:

**Q6.5b** *Interview:* Why not store a hash every tick?

> Cost (a hash per tick, bigger files) for little gain: a mismatch is found
> at most 60 ticks late, and the side-by-side determinism check can find
> the exact tick. Denser checkpoints mean earlier detection; it's a
> trade-off.

You:

**Q6.5c** Why does the verifier report only the first mismatch?

> Once the states differ, every later state differs too; repeating the
> warning adds nothing. The first one says where to look.

You:

**Q6.5d** Adding checkpoints changed the file. What did that mean for the
format version, and for old files?

> The version went from 1 to 2. The reader accepts 1 and 2 (a version 1
> file plays with nothing to check) and refuses anything newer.

You:

**Q6.5e** Why does the hash have to be taken after the step, on the same
tick number, in both recorder and player?

> Both must hash the same moment; a hash taken before the step labelled
> with the next tick would compare different states and report false
> mismatches (a planted bug showed exactly that).

You:

**Q6.5f** *Interview:* Where else is this idea used?

> Lockstep multiplayer games send state hashes every few ticks to detect
> desyncs; replay systems verify playback; CI compares golden hashes.

You:

## P6.6 Keyframes

**Q6.6a** *Interview:* Why can't an input recording jump straight to tick
5,000, and how do keyframes fix that?

> It only holds commands, so the state at tick 5,000 needs 5,000 steps from
> the start. Keyframes are full snapshots every N ticks: restore the latest
> one at or before the target and simulate at most N − 1 ticks.

You:

**Q6.6b** What is the trade-off in choosing the keyframe interval?

> Shorter interval: faster jumps (fewer ticks to re-simulate), more memory.
> Longer: less memory, slower jumps. 120 ticks: at most 119 ticks to
> re-simulate, one snapshot a second.

You:

**Q6.6c** Why is a keyframe a copy of the whole `World` and not just the
`WorldState`?

> The physics engine can keep state of its own. MuJoCo's `mjData` holds warm
> start and solver state; restoring only our state into a MuJoCo world that
> has moved on gives a slightly different continuation. Copying the World
> clones the engine too. (For the box engine the WorldState alone is enough:
> its grid is scratch space.)

You:

**Q6.6d** How does `latestAtOrBefore` find the right keyframe, and why
`upper_bound` and a step back?

> `upper_bound(t)` gives the first keyframe after t; the one before it is
> the latest at or before t. If `upper_bound` is the first element, there is
> none. `lower_bound` would return the keyframe *at or after* t: wrong
> between keyframes.

You:

**Q6.6e** Why a `std::map` keyed by tick?

> Ordered, so "at or before" is a logarithmic search; keyframes can be added
> in any order (after a jump back, re-simulation passes old ticks); and
> `contains` stops duplicates. A sorted vector would be faster to search but
> needs care when inserting out of order.

You:

**Q6.6f** *Interview:* How much memory, and what would you do for a
2-hour replay?

> About 6 KB per keyframe on the box engine for 30 objects, about 340 KB on
> MuJoCo. For long replays: cap the count and thin old keyframes (keep every
> 2nd, 4th... further back), or spill to disk, or store differences from the
> previous keyframe.

You:

**Q6.6g** One planted "bug" wasn't caught. Why was that correct?

> It didn't change behaviour: building the keyframe by restoring the state
> into a fresh copy of the same world, at the same tick, gives the same
> World (the engine's state matches at that moment). A change that behaves
> identically (an "equivalent mutant") can't be detected and needn't be.

You:

## P6.7 Timeline scrubbing

**Q6.7a** *Interview:* Describe the seek algorithm for a deterministic
replay with keyframes.

> Find the latest keyframe at or before the target. If the current world
> is already between that keyframe and the target, carry on from it;
> otherwise copy the keyframe into the world. Then step forwards with the
> recorded commands to the target, capturing keyframes passed.

You:

**Q6.7b** Why does seeking sometimes carry on from the current world
instead of restoring the keyframe?

> Going a few ticks forwards from where you are is cheaper than going back
> to the keyframe and redoing the ticks already done (130 → 135: 5 ticks
> instead of 15).

You:

**Q6.7c** Why is the result bit-identical to playing straight through?

> The keyframe is an exact copy of the world at its tick (engine
> included), and the steps after it are the same deterministic steps with
> the same commands.

You:

**Q6.7d** Why are keyframes captured during a seek?

> The first trip forwards fills them in, so later jumps into that part of
> the timeline start close by. Jumping far ahead of what has been played
> also leaves keyframes behind.

You:

**Q6.7e** What's the worst-case cost of a seek, and what decides it?

> About interval − 1 ticks (119) when going backwards or far forwards into
> territory with keyframes; a first trip forwards into new territory costs
> the distance from the current tick. Measured: ~11 ms for 119 ticks in
> the debug build.

You:

**Q6.7f** After jumping back, the replay passes the same checkpoints
again. What had to change in the verifier?

> It counts distinct checkpoints reached (a flag per checkpoint), so "N of
> M checkpoints match" never exceeds M.

You:

## P6.8 Replay controls

**Q6.8a** What happens, step by step, when you drag the timeline slider to
tick 150 while the replay is at 600?

> The panel reports `seek = 150` as an action; the app calls `seekReplay`,
> which clamps the tick and calls `seekTo`: the keyframe at 120 is copied
> into the world and 30 ticks are simulated with the recorded commands. The
> renderer, overlays and panel then draw the new snapshot; the trails see
> the tick go backwards and start again.

You:

**Q6.8b** Why compute jump targets with a separate `scrubTarget` function?

> It's the one piece of logic in the controls that can be wrong at the
> edges (going below 0 with unsigned numbers wraps round; going past the
> end). As a pure function it is unit-tested without a window.

You:

**Q6.8c** *Interview:* `std::uint64_t tick = 50; tick - 120` is what?

> 2⁶⁴ − 70, about 1.8 × 10¹⁹: unsigned subtraction wraps round. Clamp
> before subtracting (`tick > by ? tick - by : 0`).

You:

**Q6.8d** What can't the automated tests check here, and how was the rest
covered?

> Mouse dragging and key presses need a real window. The same code paths
> are reached through `--seek` (headless and screenshots), and a picture
> check finds the slider's handle a quarter of the way along at tick 150 of
> 600.

You:

**Q6.8e** Why do arrow keys repeat when held, but Space doesn't?

> Scrubbing is a "keep going" action; toggling pause on every repeat would
> flicker. The input class keeps presses and repeats apart, and only the
> scrub keys accept repeats.

You:

## P6.9 Scrub test

**Q6.9a** *Interview:* What is a property test, and what property does
the scrub test check?

> A test that states something true for all inputs and checks it on many
> generated ones. Here: after any sequence of jumps, the state at each
> landing equals the straight play's state at that tick.

You:

**Q6.9b** What is the test's oracle, and why is it trustworthy?

> The hashes from one straight play from tick 0, kept for every tick. It
> uses none of the keyframe or seek code, so a bug there can't also be in
> the expected answers.

You:

**Q6.9c** Why is the random generator seeded?

> So a failure is repeatable: the same jumps every run, and the failing
> jump's index and target are printed.

You:

**Q6.9d** Why run the property with keyframe spacings of 1, 7, 120 and
1000?

> Each exercises different paths: every tick a keyframe; spacings that
> don't divide the run evenly; the normal case; and none but tick 0, where
> every jump re-simulates from the start.

You:

**Q6.9e** A planted bug cleared the stored contacts when restoring a
keyframe. Why did the scrub test catch it on the box engine?

> The next step's solver warm-starts from last step's contact impulses;
> without them the first step after a jump differs, and the hash (which
> includes the impulses) differs.

You:

**Q6.9f** What does "done when" for Phase 6 require, and which test shows
it?

> A recorded run replays with matching hashes at every checked tick,
> including after scrubbing backwards: the test that plays to 450, jumps
> back and forth six times, plays on to 600 and gets 10 of 10 checkpoints
> matching.

You:
