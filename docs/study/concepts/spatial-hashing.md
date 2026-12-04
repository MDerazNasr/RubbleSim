# Spatial hashing: finding nearby objects fast

Used in: P3.11 (the broadphase grid), P3.12 (checked against brute force),
P4.5 (drawing the cells), P6.1 (the occupancy grid uses the same cell maths).
Builds on [collision-detection.md](collision-detection.md) (broadphase,
AABBs).

## The problem

The broadphase must find every pair of objects whose bounding boxes overlap.
The obvious way, P3.3's brute force, compares every object with every other:

```text
pairs to compare = n (n − 1) / 2
  100 objects →       4,950
1,000 objects →     499,500
4,000 objects →   7,998,000
```

Double the objects and the work goes up **four times**: it grows with n², or
"O(n²)". Yet in a real scene almost all of those pairs are far apart: a crate
in one corner can't touch a crate in the other. We want to compare only
objects that are **near each other**.

## The idea: put space into buckets

Cut space into equal cubes, called **cells**, of side `s` (the cell size).
Every object is listed in each cell its bounding box touches. Two boxes that
overlap share at least one point, and that point is in some cell, so **both
are listed in that cell**. Therefore:

> Only objects that share a cell can overlap. Compare only those.

```text
 z
 ^   +-----+-----+-----+-----+
 |   |  A  | A B |     |     |      A and B share a cell: compare them
 |   +-----+-----+-----+-----+
 |   |     |     |     |  C  |      C shares no cell with anyone: never compared
 |   +-----+-----+-----+-----+
 +------------------------------> x
```

The grid is **conservative**: sharing a cell doesn't mean overlapping (A and B
might just be close), so each shared-cell pair still gets the exact AABB test.
But it never misses a pair. Speed depends on the grid; correctness doesn't.

### Which cell is a point in?

On each axis, the cell number is how many whole cells fit below the point:

```text
cell x = floor(x / s)        s = 1 m:   x = 2.7 → 2,   x = −0.5 → −1
```

Use **floor** (round down), not a plain conversion to an integer, which rounds
towards zero: that would put −0.5 into cell 0 together with +0.5, making cell
0 twice as wide.

A box from `min` to `max` covers every cell from `cell(min)` to `cell(max)` on
each axis: a small box 1 to 8 cells, a 3 m box in 1 m cells 27 to 64.

### Why "hash"?

The world is unbounded, so we can't make an array with one slot per cell.
Instead each cell's coordinates are turned into a single number, a **key**,
and only cells with something in them exist. Two classic ways:

1. **Hash table** (Teschner et al. 2003, the usual textbook version): mix the
   coordinates into a number, e.g. `(x·73856093) xor (y·19349663) xor
   (z·83492791)`, take it modulo a table size, and use that bucket. Different
   cells can land in the same bucket (a **hash collision**); that only adds
   extra comparisons, because every candidate still gets the exact test.
2. **Packed key** (RubbleSim): give each coordinate 21 bits of a 64-bit number.
   Different cells always get different keys, so there are no collisions.
   Coordinates past ±1,048,575 cells are clamped into the edge cells (slower,
   never wrong).

### Finding objects in the same cell: sort

RubbleSim doesn't keep a table at all. Each step it makes a list of
(key, object) **entries**, one per cell an object touches, and **sorts** it.
Entries with the same key end up next to each other, so each cell's objects
are a run in the list. Compare all pairs within each run.

```text
sorted entries: (k1,A) (k1,B) (k2,B) (k3,C) (k4,A) (k4,B)
runs:           [ A B ]  [ B ]   [ C ]   [ A B ]
compared:        A–B                       A–B   ← found twice
```

Why sort instead of a hash map:

- **Deterministic:** the order depends only on keys and ids, never on memory
  addresses or the hash map's internal layout. RubbleSim must give the same
  result on every run (Phase 5 replays depend on it).
- **Cache-friendly:** one flat array, read front to back.
- **Simple:** no buckets to clear, nothing allocated per cell.

The cost is the sort: O(m log m) for m entries. Hash tables avoid that, and
engines that rebuild every frame from scratch often use one; others sort.

### Pairs found more than once

Two objects sharing several cells are compared in each of them. Two ways out:

- **Sort and remove repeats** (RubbleSim): the pairs must be sorted anyway, for
  a fixed solver order, so `std::unique` afterwards is free.
- **Owner cell:** only report a pair in the one cell that contains the min
  corner of their overlap region. No duplicates are produced at all.

### Very large objects

The floor slab of a 40 m arena would sit in 1,600 cells of 1 m, all of them
pointless (nothing ever goes into the floor). Objects covering more than 64
cells are kept **out of the grid** and compared with every object directly:
a handful of big objects × n is far cheaper than thousands of entries.
Engines do the same, or use a hierarchical grid (several cell sizes).

## Choosing the cell size

| Cells too small | Cells too big |
| --- | --- |
| Each object fills many cells: lots of entries, lots of repeats | Many objects share a cell: back towards comparing everything |

Rule of thumb: about the size of a typical object, or a bit bigger. RubbleSim
uses 1 m (crates are 0.3 to 1 m), set per scenario (`cell_size`). Mixed sizes
(pebbles and girders) are the weakness of a single grid: then use a
hierarchical grid, or a tree.

## How fast?

If objects are spread out and about cell-sized, each cell holds a few objects,
so the work is about proportional to n (plus the sort, n log n). Measured
(release build, 1 m cells, rubble spread over a floor):

```text
objects   brute force   spatial hash
  1,000      2.8 ms        0.13 ms
  4,000     39   ms        0.82 ms
 16,000    427   ms        3.9  ms
```

Worst case: everything in one cell (a dense pile in one spot) is O(n²) again.

## Other broadphases (for "why not X?")

| Method | Idea | Good at | Weak at |
| --- | --- | --- | --- |
| Brute force | Every pair | Tiny scenes; obviously correct | n² |
| **Uniform grid / spatial hash** | Buckets by position | Many similar-sized objects; rebuild every step | Mixed sizes; dense clumps |
| Sweep and prune (sort and sweep) | Sort box ends along an axis, sweep | Scenes where little moves each step (keep it sorted incrementally); Bullet, PhysX use it | Many objects lined up on the sweep axis |
| BVH (bounding volume hierarchy) / dynamic AABB tree | Tree of boxes around boxes | Mixed sizes; ray casts; Box2D's broadphase | More code; tree upkeep as objects move |
| Octree / quadtree | Recursively split space | Uneven density | Objects on split planes; rebuild cost |

## How to say it in an interview

- "A spatial hash buckets objects into uniform cells by position; only objects
  sharing a cell can overlap, so only those are tested. With roughly cell-sized
  objects that takes brute force from O(n²) to about O(n)."
- "Cell coordinates are floor(position / cell size); floor, not truncation,
  or the cells around zero double in size."
- "I pack the three cell coordinates into a 64-bit key and sort (key, id)
  entries instead of using a hash map: deterministic, cache-friendly and no
  collisions. Pairs found in several shared cells are removed after sorting,
  which I need anyway for a fixed solver order."
- "Big objects like the floor stay out of the grid and are tested directly."
- "Cell size about the typical object size; for mixed sizes I'd use a
  hierarchical grid or a dynamic AABB tree, and for mostly static scenes sweep
  and prune with incremental sorting."
- "I measured 4,000 objects at 39 ms brute force versus 0.8 ms with the grid,
  and checked it finds exactly the same pairs as the brute force."
