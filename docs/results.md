# Results

Everything RubbleSim claims, measured. The scope asks for three tables:
scenarios, performance and exports. Each is generated from saved
measurements in `benchmarks/results/`, and a test fails if a table and its
data disagree.

- Machine: Apple M4 laptop (10 CPU cores, its own GPU), macOS, optimised
  build.
- How the simulation works: [architecture.md](architecture.md),
  [collision_system.md](collision_system.md) and
  [replay_system.md](replay_system.md).
- What it doesn't do: [limitations.md](limitations.md).

## Table 1: scenarios

Each scenario runs its own scripted drive from its seed, so these numbers
are exact and repeat on every run of this build.

- **Objects:** free objects plus static scenery (walls, blocks). The robot
  is not counted.
- **Contact pairs:** pairs of objects touching. Ground contacts are left
  out on MuJoCo, so the two engines count the same way.
- **Settling time:** from the first motion until nothing (but the robot)
  has moved faster than 5 cm/s for 0.5 s.
- **Path cleared:** the share of the path's cells blocked at the start
  that are free at the end. The floor map has 10 cm cells.

<!-- results-scenarios:start -->
| Scenario | Engine | Objects (free + static) | Contact pairs (peak / at end) | Settling time | Path cleared | Sim cost per tick |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Blocked doorway | Box (ours) | 22 + 7 | 17 / 10 | 6.36 s | 100.0% | 4 µs |
| Stack collapse | MuJoCo | 18 + 5 | 19 / 10 | 4.78 s | n/a (no path) | 160 µs |
| Narrow path | Box (ours) | 15 + 7 | 17 / 13 | 4.24 s | 81.4% | 3 µs |
| Pipe and plank jam | MuJoCo | 21 + 7 | 35 / 30 | still moving at 18 s | 49.7% | 476 µs |

One scripted run of each scenario's own length, headless, optimised build. Every number but the cost is deterministic: 3 runs per scenario gave the same state hash, and the cost is their median. Regenerate with `scripts/results_tables.py measure`.
<!-- results-scenarios:end -->

What the rows show:

- **Blocked doorway:** the robot clears the whole doorway. Pieces stop
  moving 6.4 s after the first push.
- **Stack collapse** has no path to clear. It measures a tower coming down
  (on MuJoCo, so crates tip and tumble) and settling.
- **Narrow path:** 81% of the corridor's blocked cells are cleared. From
  5.75 s the pieces jam between the corridor's walls and nothing changes,
  though the drive pushes on until 8 s (lesson P7.13).
- **Pipe and plank jam** is a stress scene. The 1.2 m gap is narrower than
  most pieces are long, so the heap wedges at about 3 s and only half the
  approach clears. Widening the gap to 4.2 m clears 97.7% (lesson P7.16),
  which shows the gap causes the jam. It has the most contacts, and it
  **never stays settled in the optimised build**. A pipe lying on the
  wedged heap rocks slowly and wakes again every few seconds:
  - in an 18 s run it is still moving at the end;
  - in 30 s and 60 s runs it last came to rest at 29 s and 50 s.

  The debug build happens to settle at 13 s. See
  [limitations](limitations.md#physics-mujoco-scenes).
- **Cost:** our box engine takes 3–4 µs a tick on these scenes. MuJoCo
  takes 160–480 µs, because it models rotation, true shapes and rolling.
  Both are far inside the 8,333 µs a 120 Hz tick allows.

## Table 2: performance

The benchmark scenes (`configs/bench_{50,100,250,500}.json`) are one rubble
field at four sizes, equally crowded, with the robot driving through it on
the box engine. Each frame runs one simulation step and draws the scene.

<!-- results-performance:start -->
| Objects | FPS avg | Frame p50 | Frame p95 | Sim ms | Broadphase ms | Render ms |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 50 | 3,031 | 0.327 ms | 0.348 ms | 0.006 | 0.003 | 0.324 |
| 100 | 2,976 | 0.327 ms | 0.374 ms | 0.011 | 0.005 | 0.325 |
| 250 | 2,571 | 0.364 ms | 0.461 ms | 0.022 | 0.013 | 0.367 |
| 500 | 2,214 | 0.443 ms | 0.507 ms | 0.039 | 0.026 | 0.413 |

Drawn runs (offscreen, 1280 × 720, waiting for the GPU): median of 3 runs, 1,200 frames each, optimised build, Apple M4 (10 cores), GPU Apple M4. Same source as the README's table: `benchmarks/results/summary.csv`, from `scripts/run_benchmark.sh`.
<!-- results-performance:end -->

What the rows show:

- **Drawing dominates.** At 500 objects a frame is 0.44 ms: 0.41 ms of
  drawing and 0.04 ms of simulation.
- **Simulation grows about linearly** (0.006 ms → 0.039 ms for 10× the
  objects). The spatial hash keeps the pairs checked roughly proportional
  to the objects, not to their square.
- **Instanced batching** draws 500 objects in 5 draw calls. Before batching
  it took 509 calls and 1.06 ms a frame, with byte-identical pictures.
- **Spatial hash against brute force:** 47× faster at 4,000 objects
  (0.8 ms against 39 ms, lesson P3.11).
- **MuJoCo** isn't in the table, because the benchmark scenes use the box
  engine. Measured once with the same scenes switched to MuJoCo (600
  ticks, simulation only): 0.28, 0.49, 0.55 and 0.57 ms a step at 50, 100,
  250 and 500 objects, p95 at most 1.2 ms. The cost stays flat because
  settled objects sleep.

## Table 3: exports

One `--export-frame` writes the seven outputs the scope asks for, and every
export run also keeps its replay. The camera picture, depth and object ids
come from one offscreen render of the sensor camera, listed on its own
row.

<!-- results-exports:start -->
| Output | Resolution / grid size | Export time (per frame) | File size (per frame) |
| --- | --- | ---: | ---: |
| Sensor render (shared by the three images) | 640 × 480 (three passes) | 2.98 ms | no file |
| RGB | 640 × 480, 8-bit RGB | 7.56 ms | 48.8 KB |
| Depth | 640 × 480, 16-bit mm | 4.25 ms | 18.6 KB |
| Object ID mask | 640 × 480, 16-bit ids | 4.59 ms | 9.1 KB |
| Occupancy map | 100 × 100 cells of 0.10 m | 0.31 ms | 866 B |
| Contact heatmap | 100 × 100 cells of 0.10 m | 0.31 ms | 1.3 KB |
| Pose JSON | 30 objects | 0.36 ms | 29.4 KB |
| Contacts JSON | contacts of that tick | 0.11 ms | 5.9 KB |
| Replay JSON | 900 ticks | copied once per export | 10.1 KB (once per export) |

The blocked doorway's `scripts/export_demo_frames.sh` run: 10 frames, medians over the frames, optimised build. Times include encoding and writing the file; the sensor render is the three GPU passes and reading them back. From `benchmarks/results/exports.csv`.
<!-- results-exports:end -->

What the rows show:

- **A full frame costs about 20 ms** (the render plus every file, adding
  up the medians), so a 10-frame export takes about a quarter of a
  second with the checks. Exporting is done
  from a replay, not while the simulation runs live, so it never slows the
  simulation.
- **PNG encoding is the biggest cost.** The 8-bit RGB picture takes
  8 ms; the 16-bit depth and id images compress better and are smaller.
- **Small files:** about 115 KB per frame in all, about 1.1 MB for 10
  frames.

## Reproduce

| Table | Command | Time |
| --- | --- | --- |
| 1 and 3 | `scripts/results_tables.py measure` | under a minute |
| 2 | `scripts/run_benchmark.sh` (it rewrites the tables itself) | about 15 seconds, plus the optimised build the first time |

Close other apps and plug the laptop in first: a busy machine measured
twice as slow (lesson P8.2).
