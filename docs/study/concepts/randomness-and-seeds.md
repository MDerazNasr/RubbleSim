# Randomness and seeds

Used in: P2.9 (seeded generation), Phase 5 (replay), Phase 7 (benchmarks).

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
  scene. Scenario files store the seed; replays (Phase 5) rely on it.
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

## How to say it in an interview

> "Generation is seeded: a SplitMix64 generator, plus my own float conversion,
> because standard distributions aren't portable across standard libraries. All
> draws happen in a fixed order, so a seed fully determines the scene, and
> tests check two builds are byte-identical."
