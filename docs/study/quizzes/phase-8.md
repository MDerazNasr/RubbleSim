# Phase 8 quiz: benchmarks

Answers are model answers; write your own under "You:" and mark it
confident or shaky.

## P8.1 Benchmark configs

**Q8.1a** Why does the rubble field get bigger as N grows?

> To keep the crowding (objects per square metre) the same, so the only
> thing that changes between sizes is the number of objects; a fixed floor
> would also change how many neighbours each object has.

You:

**Q8.1b** Why generate the four files from one script and test that they
match it?

> So all sizes share one recipe and nobody hand-edits one file and makes
> the comparison unfair; the test catches drift.

You:

**Q8.1c** How are whole counts per kind chosen so they add up to exactly N?

> Floor each share, then hand the leftover units to the kinds with the
> largest remainders (the largest remainder method).

You:

**Q8.1d** *Interview:* 10× the objects cost about 4× the stepping time. Why
not 10×, or 100×?

> The broadphase grid keeps pair finding near linear; resting objects
> sleep, and the robot only disturbs a strip of the field, so active
> contacts grow much slower than N. Brute force pairs would be ~100×.

You:
