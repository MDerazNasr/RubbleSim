# Percentiles and benchmark summaries

Used in: P8.4 (benchmark summaries), P8.5–P8.7 (the results table).

## The problem

A benchmark produces a list of 1,200 frame times. People want a few
numbers. Which ones, and computed how? Pick badly and the numbers lie:
an average can look fine while the game stutters every second.

## Mean, median and why one number isn't enough

- **Mean** (average): add them up, divide by how many. One 30 ms hitch
  among a hundred 1 ms frames raises the mean only to 1.29 ms: it hides
  the hitch.
- **Median**: sort them and take the middle one. Half the frames are
  faster, half slower: the **typical** frame. It ignores rare hitches
  entirely, which is good for "typical" and bad for "smooth".
- **Maximum**: the single worst frame. Shows a hitch, but one unlucky
  frame (the OS doing something) can dominate it.

## Percentiles

The **p-th percentile** is the value below which p% of the values fall.

- p50 is the median: the typical frame.
- **p95**: 95% of frames are faster, 1 frame in 20 slower. It's the
  standard "how bad does it get, regularly" number: games and web services
  both quote p95 (and p99) because users notice the slow tail, not the
  average.
- p0 is the minimum, p100 the maximum.

### Computing one exactly

There are several definitions (statistics packages list nine). We use the
most common one, linear interpolation between ranks (NumPy's default,
"type 7" in the statistics literature, `statistics.quantiles(...,
method="inclusive")` in Python):

1. Sort the n values: v[0] ≤ v[1] ≤ … ≤ v[n−1].
2. rank = p / 100 × (n − 1). This lands on index 0 for p = 0 and index
   n − 1 for p = 100.
3. If the rank is a whole number, the answer is v[rank]. Otherwise it is
   between v[⌊rank⌋] and the next value, moved along by the fractional part.

Example: 1, 2, 3, 4 and p = 95: rank = 0.95 × 3 = 2.85, between v[2] = 3
and v[3] = 4, 85% of the way: **3.85**.

Why not "the value at position ⌈p% × n⌉" (nearest rank)? It jumps in
steps and disagrees with the common tools; with only four values its p95
is simply the maximum. Matching NumPy means anyone can check our numbers.

### Cost

Sorting is O(n log n). `std::nth_element` can find one position in O(n)
on average; for 1,200 values the difference is nothing, and sorting once
makes several percentiles cheap.

## Frames per second, correctly

FPS over a run = frames ÷ total time = 1000 ÷ mean frame ms.

The tempting mistake is to average each frame's own FPS. Frames of 1 ms
and 3 ms are 1000 and 333 fps; their average is 667 fps, but two frames
in 4 ms is 500 fps. Fast frames get too much weight, because rates average
by the **harmonic mean**, not the arithmetic one.

## The summary we print

```text
summary    1200 frames: 290.1 fps; frame p50 3.40 ms, p95 4.52 ms, max 6.33 ms
summary    average ms: simulation 0.628 (broadphase 0.241, contacts 0.323), render 2.9
summary    average work: 69.8 contact pairs, 2021.6 candidate pairs, 38.7 awake objects, 509.0 draw calls
```

Time spread (p50, p95, max) for the frame; means for the parts, because
parts add up (the mean frame is the mean simulation plus the mean render;
percentiles don't add); work counts next to the times to explain them.

## Running them all (P8.5)

`scripts/run_benchmark.sh` is the one command:

1. builds the **optimised (Release)** version, because debug builds skip
   the compiler's optimisations and check extra things, so they can be
   several times slower and in different places;
2. runs every size, simulation only and drawn, **three times each**;
3. writes every frame (`raw/bench_<N>_<mode>_<run>.csv`) and one summary
   row per run (`summary.csv`).

**Why repeat?** One run can be unlucky: another program woke up, the
laptop throttled. Three runs show the spread; if they disagree a lot, the
machine wasn't quiet. The table later reports the median of the runs,
which ignores one bad run.

## How to say it in an interview

> "I report p50 for the typical frame and p95 and max for the slow tail,
> because averages hide stutter. Percentiles use linear interpolation
> between ranks, NumPy's default, and a test checks our C++ against Python
> on the same CSV. FPS is frames over total time, not the mean of per-frame
> FPS, which overweights fast frames. Means are kept for the parts because
> means add and percentiles don't."
