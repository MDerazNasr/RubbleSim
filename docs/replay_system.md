# Replay system

RubbleSim records a run as its **inputs**, not its states. A replay rebuilds
the world and feeds it the same command on each tick; determinism does the
rest. Everything here exists to make that exact and to prove that it is:

| Piece | File | Job |
| --- | --- | --- |
| State hash | `replay/StateHash` | One 64-bit fingerprint of everything that changes |
| Run comparison | `replay/Determinism` | Two worlds side by side: the first tick and field that differ |
| Recording | `replay/Recording` | Setup + run-length-encoded commands + checkpoints, as JSON |
| Playback | `replay/Player` | The recording as an `InputSource`; checkpoint verification |
| Keyframes | `replay/Keyframes` | Whole-world copies every second, in memory |
| Seeking | `replay/Timeline` | Jump to any tick, forwards or backwards, exactly |

See [architecture.md](architecture.md) for the frame loop this plugs into,
and [collision_system.md](collision_system.md) for the physics it replays.

## The guarantee

**Same binary, same machine, same scenario, same commands → bit-identical
state on every tick.** Not claimed: matching across compilers, CPUs, or
between debug and optimised builds. The two round floats differently, so
a recording notes its build kind, and the player warns when the build
differs.

The rules that make this true are listed in
[architecture.md](architecture.md#determinism-rules). The short version:
fixed timestep, one seeded RNG, sorted pairs, no fused multiply-add, no
wall clock, and all changing state in one struct.

## State hash

`hashState(WorldState)` is **FNV-1a, 64-bit** over:

- the tick and the last command;
- every object in id order: position, rotation, velocity, spin, sleep flag,
  rest timer;
- the pusher's heading;
- each contact's pair and impulses (the next step warm-starts from them).

```text
hash = 0xcbf29ce484222325
for each byte b:  hash = (hash XOR b) * 0x100000001b3   (mod 2^64)
```

- **Floats go in as their exact bit patterns.** One unit in the last place
  is a difference, and 0.0 and −0.0 hash differently: determinism means
  identical bits, not "close".
- **Integers go in little-endian**, spelled out with shifts, so the hash
  doesn't depend on the machine's byte order.
- **Constants are left out**: shape, size, mass and friction cannot change
  during a run, and bounds follow from the transform.

FNV-1a is not cryptographic. It only has to catch accidental differences,
and it is short, fast and the same everywhere. Every headless run,
screenshot and video prints the final hash. Two runs agree exactly when
their hashes agree.

## Proving determinism

`compareRuns(worldA, worldB, commands)` builds two worlds separately from
the same scenario and seed and steps them side by side. It compares hashes
before the first step and after every step. At the first difference it
reports the tick and the field, using `firstDifference`, which walks the
state in hash order:

```text
diverged at tick 412: object 7 velocity: (0.1, -2.3, 0) vs (0.1, -2.30000019, 0)
```

- `--check-determinism --ticks N` runs it on any scenario.
- `tests/check_determinism.py` runs it on every example scenario, and also
  compares two separate `--headless` **processes**. Two worlds in one
  process share the allocator and the program's addresses, which can hide
  an address-dependent bug.

## The recording format

A recording is a small JSON file (version 3). Abridged, the blocked
doorway's 7.5 s run is 10 KB:

```json
{
 "format": "rubblesim-recording",
 "version": 3,
 "program": "RubbleSim 0.1.0",
 "build": "optimised",
 "scenario": { ...the scenario file's JSON, embedded whole... },
 "catalogue": { ...the object catalogue it drew from... },
 "seed": 42,
 "physics": "box",
 "timestep": 0.008333333767950535,
 "ticks": 900,
 "initial": {
  "hash": "7a81ae34b2154fde",
  "objects": [ {"id":0,"position":[0.0,-0.06,0.0],"rotation":[1,0,0,0],"velocity":[0,0,0]}, ... ]
 },
 "commands": [[0.0,-1.0,144], [0.0,1.0,48], [-0.6,-0.8,120], [0.0,1.0,48],
              [0.6,-0.8,120], [0.0,1.0,48], [0.0,-1.0,252], [0.0,0.0,120]],
 "check_every": 60,
 "checks": [[60,"4156859afccdb16c"], [120,"e76d4ab9a300d42a"], ...]
}
```

| Field | Why it is there |
| --- | --- |
| `scenario`, `catalogue` | Embedded, so the file still replays after the scenario file is edited or deleted |
| `seed` | The seed actually used (a "fresh" random room prints and records its seed) |
| `physics`, `timestep` | A different engine or timestep can't reproduce the run |
| `build`, `program` | Different rounding or code may drift; the player warns |
| `initial` | The start hash and each object's start, to say *which* object differs if a rebuilt world starts elsewhere |
| `commands` | `[x, z, ticks]` runs: a held key is one entry. 900 ticks became 8 entries |
| `checks` | The state hash every 60 ticks and after the last: 15 for this run |

Floats are written as the shortest decimal that reads back to the same
value, so the file is exact and still readable. Versions 1 (no checkpoints)
and 2 (no catalogue) still load.

**Why inputs and not states?** An object's changing state is about 50
bytes per tick even in binary: about 11 MB a minute for this scene's 30
objects, against 10 KB here. Inputs are tiny and easy
to diff. They need determinism, which the project guarantees and tests
anyway. Storing states would also make the replay unable to catch a
physics change; with inputs, a changed engine shows up as a checkpoint
mismatch.

## Playback

`ReplayInput` is just another `InputSource`. Asked for tick *t*'s command,
it binary-searches the cumulative ends of the runs, so any tick can be
asked for in any order. After the last recorded tick it answers "stand
still". The whole app, with its window, panel, overlays, screenshots,
videos and exports, therefore replays with no separate replay mode.

Before playback, `checkReplayStart` compares the rebuilt world with the
recording:

- a different timestep is an error;
- a different start names the first object that differs;
- another build kind or program version is a warning.

As it plays, `ReplayVerifier` compares the state hash on every checkpoint
tick:

- the panel shows "Checkpoints 11 of 15 match", or "DIFFERS from the
  recording at tick N";
- a headless replay **exits 1** on a mismatch, so CI can fail on it;
- only the first mismatch is reported, because everything after it
  differs too.

## Keyframes and seeking

Scrubbing a timeline needs jumps, backwards as well as forwards. Physics
can't be run backwards: collisions and friction lose information. So the
player keeps **keyframes** and re-simulates forwards from them.

```text
KeyframeStore: a copy of the whole World every 120 ticks (1 s), tick 0 included
               std::map<tick, World>, filled as playback passes each second

seekTo(world, target):
  k = latest keyframe at or before target
  start from the current world if it lies between k and target   (small steps stay cheap)
  otherwise from a copy of keyframe k
  step forwards with the recorded commands to target, capturing keyframes passed
```

- **Cost is bounded:** at most 119 ticks to re-simulate for any jump.
  Re-running from tick 0 would cost 70 ms at tick 600, and seconds in long
  runs.
- **The landing is exact:** the result is the state a straight play from
  tick 0 reaches. Tests compare the state after jumps back and forth
  with an uninterrupted run, on both engines.
- **A keyframe is a whole `World` copy, not just `WorldState`.** MuJoCo
  keeps solver state in `mjData` (warm-start accelerations), and that
  shapes the next step. Restoring only `WorldState` into a MuJoCo world
  continued close to the original, but not bit for bit (measured). Copying
  the `World` clones the engine with it.
- **Memory:** a MuJoCo keyframe is about 340 KB. For very long MuJoCo
  replays, thinning or disk-backed keyframes would be the next step.

The panel's timeline offers a slider and the buttons `|< −1s −1 +1 +1s >|`.
The keys are Left/Right (a tick, or a second with Shift) and Home/End.
All of them go through `scrubTarget` (pure and clamped to the recording)
and then `seekTo`. `--seek TICK` reaches the same path headless and in
screenshots.

## What uses replays

| Feature | How |
| --- | --- |
| `--record FILE` | Any run: the window, headless, a scripted scenario, a person taking over the script |
| `--replay FILE` | The window (with timeline), `--headless` (verifies, exits 1 on mismatch), `--screenshot`, `--video` |
| Sensor export | `--export-frame` copies the replay into the dataset folder. Re-exporting from it gives byte-identical files |
| Videos | `make_video.sh` and `make_demo_video.py` film recordings, and keep them beside the video |
| Determinism tests | Every example scenario, in process and across processes |

## Tests

| What | How |
| --- | --- |
| Hash | Matches FNV-1a's published test values; integers least significant byte first; floats as exact bits; constants left out; swapping two objects changes it |
| Determinism | A scenario built twice runs identically on both engines; a hidden difference is found on the tick it first matters, with the lowest differing field; every example scenario across two processes (`check_determinism.py`) |
| Format | Reads back exactly; held commands stored once with a count; version 1 files still load; anything that isn't a recording is refused |
| Playback | Each tick gets its recorded command, then none; a different start names the object; another build, version or timestep is warned about |
| Verification | A drifting replay is reported once, at the first checkpoint it misses |
| Keyframes | Going on from a keyframe gives exactly the straight run; why a keyframe must be a whole World on MuJoCo |
| Seeking | Scrubbing lands where playing straight through does (box and MuJoCo, contacts included); any keyframe spacing gives the same states; a short step forwards carries on instead of restoring |
| End to end | Record → replay → the same final hash; record → export → re-export from the export's own replay → identical files |

## Limits

- Exactness holds only within one build on one machine. Cross-platform
  determinism would need fixed-point maths or a strict cross-platform
  engine (such as Jolt's deterministic mode).
- Keyframes live in memory. Long MuJoCo replays grow by about 340 KB a
  second.
- A recording made by one build kind usually diverges in the other. This
  is warned about, not fixed.
