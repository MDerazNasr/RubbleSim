# Randomness and seeds

Used in: P2.9 (seeded generation), Phase 6 (replay), Phase 8 (benchmarks).

## Computers fake randomness

A **pseudo-random number generator** (PRNG) is a function that keeps some
**state** (a number) and, each time you ask, scrambles it into a new value that
looks random. The starting state is the **seed**. The same seed always gives
exactly the same sequence; that's the point.

```text
seed 42 → 0x63b..., 0x1f0..., 0xa92..., ...  (every run, every machine)
seed 43 → a completely different sequence
```

## Why seeds matter

- **Reproducibility:** "seed 42 crashed" lets anyone rebuild the exact same
  scene. Scenario files store the seed; replays (Phase 6) rely on it.
- **Variety on demand:** a new seed gives a new layout without editing the file.
- **Testing:** tests can check exact results, and a benchmark can run 100 seeds.

## SplitMix64, the generator we use

```cpp
state += 0x9E3779B97F4A7C15;           // step a counter by a big odd number
z = (state ^ (state >> 30)) * 0xBF58476D1CE4E5B9;
z = (z ^ (z >> 27)) * 0x94D049BB133111EB;
return z ^ (z >> 31);                   // scramble: nearby counts look unrelated
```

- 64 bits of state, a few operations, fast, good quality for simulation (not for
  cryptography).
- Published reference outputs exist, so a test checks we got it exactly right.
- Common alternatives: `std::mt19937` (Mersenne Twister: bigger state, slower),
  PCG and xoshiro (also small and fast).

## The portability trap

`std::mt19937` is fully specified by the C++ standard, but
`std::uniform_real_distribution` is **not**: libstdc++ (Linux), libc++ (macOS)
and MSVC can turn the same raw numbers into different floats. Same seed,
different machine, different scene. So RubbleSim makes its own floats: take the
top 24 bits (a `float` holds exactly 24 bits of precision) and scale by 2⁻²⁴.

## Generating a scene

Each rule ("14 rubble in this area") draws, in a fixed order: size, turn,
colour, then positions until one is free (**rejection sampling**: try a random
spot, reject it if it overlaps, try again, up to 50 times). Because every draw
happens in the same order, the same seed always gives the same scene.

One generator per purpose keeps things stable: if Phase 3 also used this
generator, adding one draw there would shift every later number and change the
layout. Seeds can be split (a new `Random` per purpose seeded from the first).

## A different world every run, still repeatable (P7.5)

The learner wanted a different mix of objects every run. That seems to
fight determinism, but it doesn't: randomness only has to be **chosen once,
at the start, and remembered**.

1. **Fresh seed.** A scenario with `"seed": "fresh"` gets a new seed each
   run from `std::random_device`, which asks the operating system for
   unpredictable bits (from hardware noise and timing). It is used **once**,
   to pick the seed, never inside the simulation.
2. **Print it.** "Seed 752415 (fresh: repeat this run with --seed 752415)".
   A run worth investigating can be reproduced exactly.
3. **Everything else from the seed.** The scene's portable generator
   (SplitMix64) draws how many objects, which kinds, which colours, where,
   which way they face: the same seed gives the same room on any machine.
4. **Recordings keep it.** The seed used and the object catalogue go into
   the recording, so the replay rebuilds the same room even if the
   catalogue file changes later.

This is the standard pattern in procedural games ("world seeds"),
randomized testing (log the seed of a failing run) and machine-learning
experiments (record every seed).

**Drawing a mix.** For each object: pick a kind uniformly among those not
yet used up (a cap per kind stops one kind filling the room), pick one of
its colours, a heading, then try up to 50 random spots until one is clear
of everything placed so far (**rejection sampling**). An object that finds
no room is skipped, so a crowded area gets fewer objects rather than
overlapping ones.

## How to say it in an interview

> "Generation is seeded: a SplitMix64 generator, plus my own float conversion,
> because standard distributions aren't portable across standard libraries. All
> draws happen in a fixed order, so a seed fully determines the scene, and
> tests check two builds are byte-identical."
