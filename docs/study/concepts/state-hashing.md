# State hashing: a fingerprint of the whole world

Used by: P6.1 (the hash), P6.2 (determinism test), P6.5 (replay
verification), P6.9 (scrub test). Builds on
[simulation-loop.md](simulation-loop.md) (state and step) and
[randomness-and-seeds.md](randomness-and-seeds.md) (determinism).

## The problem

RubbleSim promises **determinism**: the same scenario, seed and commands
always give exactly the same run. Phase 6 builds replay on that promise:
record the commands once, feed them back later, get the same rubble pile.

How do you *check* that two runs are the same? Comparing every object of
every tick means storing the whole world for every tick: 30 objects × 60
bytes × 120 ticks a second is 216 KB a second, and a thousand objects is
7 MB a second. Instead, boil the world down to one 64-bit number, a
**fingerprint**, each tick. Same state, same number; any difference, almost
certainly a different number. Compare 8 bytes instead of megabytes.

## What a hash function is

A **hash function** turns any amount of data into a fixed-size number:

- **Deterministic:** the same input always gives the same output.
- **Spreads differences:** changing one bit of input changes about half the
  bits of output (the "avalanche" property), so near-identical states don't
  get near-identical hashes.
- **Not reversible, not unique:** 2⁶⁴ possible outputs, infinitely many
  inputs, so different inputs *can* give the same hash (a **collision**).

**How likely is a collision?** For one comparison between two different
states, 1 in 2⁶⁴ (about 1 in 18 billion billion). Comparing hashes every tick
of a million-tick run, the chance any comparison is fooled is about 10⁻¹³.
(The **birthday bound**: collisions among *many* stored hashes become likely
around 2³² of them, about 4 billion; we never compare that many.)

**Cryptographic or not?** Cryptographic hashes (SHA-256) make it infeasible
for an *attacker* to build a collision on purpose. Nobody is attacking our
physics, so a fast non-cryptographic hash is right.

## FNV-1a

The **Fowler–Noll–Vo** hash, variant 1a, 64-bit:

```text
hash = 14695981039346656037          (the "offset basis", 0xcbf29ce484222325)
for each byte b:
    hash = hash XOR b
    hash = hash × 1099511628211      (the "FNV prime", 0x100000001b3)
                                      (modulo 2^64: let it wrap)
```

- **XOR** mixes the byte into the low bits.
- **Multiplying by the prime** spreads those bits upwards: each byte
  affects every later bit of the hash.
- **Wrapping:** in C++, unsigned arithmetic is defined to wrap modulo 2⁶⁴, so
  the overflow is exactly what we want (signed overflow would be undefined
  behaviour).
- **FNV-1 vs FNV-1a:** FNV-1 multiplies first, then XORs; 1a's order mixes
  the last byte better. The published test values ("a" →
  `af63dc4c8601ec8c`) tell them apart, which is why our test checks them.

**Alternatives:** xxHash and wyhash (much faster on large data, more code or
a dependency), CRC-32 (designed for transmission errors; 32 bits is too few
for millions of comparisons), MurmurHash. FNV-1a hashes a byte at a time,
which is slow for big data, but a 1,000-object world is ~60 KB: well under a
millisecond.

**Why not `std::hash`?** The standard doesn't say what `std::hash` returns.
It differs between compilers and library versions, and some implementations
are the identity for integers. A replay file written on one machine must
verify on another, so the hash has to be defined by us, exactly.

## Feeding it the state: bytes, but which bytes?

The hash eats bytes. The world is floats, integers and booleans. Three
decisions:

### 1. Floats as their exact bits

A `float` is 32 bits in the **IEEE 754** format: 1 sign bit, 8 exponent bits,
23 fraction bits. `1.0F` is `0x3f800000`. We hash those 32 bits
(`std::bit_cast<std::uint32_t>(value)`: same bits, read as an integer; no
conversion).

- Rounding the value first (to mm, say) would hide differences that grow:
  chaotic systems (piles of rubble) turn a difference of one last bit into a
  different pile within seconds. Determinism means *identical bits*.
- Casting to an integer (`(uint32_t)0.25F` is 0) would merge different values.
- Side effects: `0.0` and `-0.0` are equal as numbers but have different
  sign bits, so they hash differently. That's correct: if one run has `-0.0`
  and the other `0.0`, they did different arithmetic, and dividing by them
  gives −∞ vs +∞. NaN ("not a number") has many bit patterns; a NaN in the
  state is a bug anyway.

### 2. Byte order, spelled out

A `uint32_t` of `0x04030201` is stored in memory as bytes `01 02 03 04` on
x86 and ARM (**little-endian**, least significant first) but `04 03 02 01`
on big-endian machines. If the hash read memory directly, the same state
would hash differently on different machines. So the hasher takes each
number apart with shifts (`value >> 0`, `>> 8`, ...) and always feeds the
least significant byte first. Same bytes, every machine.

### 3. Field by field, not the struct's raw memory

Why not hash `sizeof(Object)` bytes straight from memory? Because of
**padding**: the compiler inserts unused bytes between fields to align them
(a `float` wants to start at a multiple of 4). Padding bytes hold whatever
was in memory before, so two equal objects can differ in raw bytes. (We
named `Object`'s one padding byte, `reserved`, for this reason; but any new
field could add more.) Field by field also means:

- **We choose what counts.** Only the state that changes and decides the
  future: position, rotation, velocity, spin, sleep flag, rest timer, plus
  the tick, the last command, the pusher's heading, and the contacts' pairs
  and impulses (the next step's solver starts from them: warm starting).
- **Left out:** constants (mass, friction, shape, size: they can't change
  during a run) and derived values (bounds come from the transform; contact
  points and normals are found afresh each step). Hashing them would cost
  time and catch nothing new.
- **Counts go first** (number of objects, of contacts). Without them, the
  byte streams of different structures could line up by accident.

## Why runs stop matching (what the hash catches)

| Cause | Example |
| --- | --- |
| Uninitialised memory | a field or padding byte never set |
| Order that depends on memory | iterating an `unordered_map`, sorting by pointer address |
| Time or randomness leaking in | using the wall clock or an unseeded generator in the step |
| Different floating-point rounding | another compiler, `-ffast-math`, fused multiply-add (`a*b+c` in one rounding) in an optimised build only |
| Threads | which thread finishes first decides the order of additions |
| Different maths library | `sin` and `exp` aren't bit-identical across platforms |

RubbleSim avoids the first four by design (sorted pairs, fixed order, seeded
generator, plain data). The fifth is real: our debug and optimised builds
already diverge (P4.8). So a replay is checked against the **same build** it
was recorded with, and the file will say which build that was.

## Finding where two runs part (P6.2)

A final hash says *whether* two runs differ; debugging needs *where*. Step
both runs side by side and compare hashes every tick (including before the
first step: building the scene must agree too). At the first mismatch,
compare field by field in the hash's order and report the first field with
both values. Differences spread through contacts tick by tick, so the first
differing tick usually points at one object or one touching pair.

Two places to run the comparison:

- **In one process** (two worlds at once): catches hidden global state
  (a `static` counter both worlds share) and anything reading the clock.
- **In two processes** (compare final hashes): each process gets different
  memory addresses (**ASLR**, address space layout randomisation) and a
  fresh allocator, so it also catches results that depend on where things
  sit in memory, which can happen to agree within one process.

## Where hashes are used in industry

- **Lockstep multiplayer games** (real-time strategy): every player
  simulates the whole game from the same inputs; each sends a state hash
  every few ticks. A mismatch is a **desync**, logged with the tick.
- **Replay systems** (racing and fighting games): verify the replay is
  reproducing the original, and detect a game patch that breaks old replays.
- **Simulation testing** (robotics): a "golden" hash after N ticks of a
  scenario turns any accidental change of behaviour into a failing test.
- **Version control and build systems** (git, Bazel): content hashes decide
  whether two files or build steps are the same.

## How to say it in an interview

- **Robotics/simulation:** "Each tick I fingerprint the dynamic state with a
  64-bit FNV-1a over the exact float bits: positions, velocities, sleep
  flags and the solver's warm-start impulses. Two runs match if every
  tick's hash matches; the first mismatching tick tells me where
  determinism broke. Debug and release builds legitimately differ because
  of FMA contraction, so replays verify against the build that recorded
  them."
- **Game engines:** "It's the lockstep desync check: hash the state, not
  the inputs, every tick or every N ticks, and compare. Exact bits, because
  a one-ulp difference grows into a different game. Collision odds at 64
  bits are negligible."
- **C++/systems:** "Field by field rather than `memcpy` of the struct,
  because padding bytes are indeterminate. Little-endian spelled out with
  shifts so the hash is the same on any machine. `std::bit_cast` to read a
  float's bits without undefined behaviour. Unsigned overflow wraps by
  definition; that's why the hash is `uint64_t`. And not `std::hash`: its
  output isn't specified."
