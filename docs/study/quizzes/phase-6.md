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
