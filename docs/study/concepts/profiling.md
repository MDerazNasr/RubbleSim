# Profiling: measuring where the time goes

Used by: P5.10 (timing panel). Comes back in Phase 7 (benchmarks) and Phase 8
(scaling to thousands of objects).

## The problem

A simulation that runs 60 frames a second has 16.7 milliseconds (ms) per
frame for everything: stepping the world, drawing it, the panel. When it gets
slow, the question is never "is it slow?" but "**which part** is slow?" Guessing
is usually wrong. You measure.

**Profiling** means measuring how long each part of a program takes (and
sometimes how much memory it uses), so you fix the part that matters.

## Two ways to measure

| Way | How | Good for | Cost |
| --- | --- | --- | --- |
| **Instrumentation** | You put timers around chosen blocks of code | Always-on numbers in the app (our panel), exact per-section times | Only measures what you chose; each timer costs a little |
| **Sampling profiler** | A tool (Instruments on macOS, `perf` on Linux, VTune, Tracy's sampler) stops the program thousands of times a second and records where it was | Finding hot spots you didn't suspect, down to single functions and lines | Run separately; statistical, not exact |

Games and simulators usually have both: a small set of always-on timers in a
debug panel, and a sampling profiler when digging.

## Clocks: wall time vs CPU time

- **Wall time:** what a clock on the wall shows passing. Includes waiting:
  for the disk, the GPU, or the operating system running another program.
- **CPU time:** how long a processor actually ran *your* code.

`std::chrono::steady_clock` measures wall time and is **monotonic**: it only
ever goes forward at a steady rate. `system_clock` is the calendar time, which
can jump (the computer syncs its time, daylight saving), so it must never be
used to measure durations. `high_resolution_clock` is just an alias for one
of the two on most systems; `steady_clock` is the safe choice.

RubbleSim's timers measure wall time on the main thread. On a quiet machine
that is nearly the CPU time of the block.

## Scoped timers (RAII)

```cpp
{
  ScopedTimer timer(sections.broadphaseSeconds); // reads the clock
  pairs = grid.findPairs(objects);
} // destructor: reads the clock again, adds the difference
```

**RAII** (Resource Acquisition Is Initialisation) ties an action to an object's
lifetime: the constructor starts it, the destructor finishes it. C++ runs the
destructor whenever the block is left: at the brace, at an early `return`, or
when an exception passes through. So a timer can't be left running by mistake.
The same pattern gives `std::lock_guard` (unlock on exit) and `std::unique_ptr`
(delete on exit).

The timer **adds** to a total instead of overwriting it, so the same total can
collect several blocks (the contact time is three blocks of the step) and
several steps (a frame runs about two steps).

## Frame time, not frames per second

Frames per second (FPS) is `1 / frame time`, and it misleads:

- 60 → 50 FPS is 16.7 → 20 ms: 3.3 ms more.
- 30 → 20 FPS is 33 → 50 ms: 17 ms more.

The same "10 FPS drop" is five times as much work in the second case. Costs add
up in milliseconds, so profilers show milliseconds. RubbleSim's graph shows
each frame's time; a steady 16.7 ms is a flat line, a hitch is a spike.

**Average and worst.** An average hides hitches: 59 frames at 16 ms and one at
100 ms average 17.4 ms, but the player sees a freeze. That is why the panel
shows the worst frame in the window too. Bigger engines show percentiles
(the 99th percentile frame time: 99% of frames were faster).

**The window.** The numbers cover the last 240 frames (4 seconds at 60 Hz),
kept in a **ring buffer**: a fixed array where each new value overwrites the
oldest, so memory never grows and nothing is copied when a value arrives.

## Vsync: why the frame is 16.7 ms even when the work is 1 ms

The screen refreshes 60 times a second. With **vsync** on (we call
`glfwSwapInterval(1)`), `glfwSwapBuffers` waits for the next refresh before
showing the new picture. So the frame time sits at 16.7 ms even if the work
takes 1 ms; the rest is waiting. That's why the panel shows the work
(simulation, render) separately from the frame: the gap is headroom.

## The GPU runs later

OpenGL calls don't draw when you make them. They are queued, and the GPU
works through the queue while the CPU goes on. So a CPU timer around
`renderer->draw` measures the cost of **issuing** the draw calls, not of the
GPU drawing them. To time the GPU, use **GPU timer queries**
(`glQueryCounter` with `GL_TIMESTAMP`), which read the result a frame or two
later. Our panel labels the row "Render (CPU)" for this reason.

## Measuring changes things (a little)

Each `steady_clock::now()` costs about 20 to 50 nanoseconds. Five timers per
step are nothing next to a step's microseconds; a timer inside the loop over
every contact would be noticeable. Put timers around whole phases, not inner
loops. And timing must never feed back into the simulation: the results would
then depend on how busy the computer was, and replays (Phase 6) would break.
A test runs two worlds with different delays between steps and checks they end
the same.

## Counting work, not just time

Time depends on the machine; counts don't. The panel also shows how many
**candidate pairs** the broadphase handed on and how many **contacts** were
found. If the broadphase time jumps, the candidate count says whether there is
more to check (a pile formed) or each check got slower (a bug). Counts are
also what benchmarks compare across machines.

## Benchmark scenes (P8.1)

A benchmark answers "how does the cost grow with the number of objects?"
That only works if **the only thing that changes is the size**:

- **Same recipe at every size.** 50, 100, 250 and 500 objects, the same
  mix (crates, planks, pipes, boxes, rubble), the same robot drive.
- **Same crowding.** The rubble field grows with N (1.5 objects per square
  metre), so each object has about as many neighbours at every size. If the
  floor stayed the same size, 500 objects would be packed tight and the
  contact work per object would grow too, mixing two effects.
- **Fixed seeds.** Each size has its own fixed seed, so every run of
  bench_250 is the same scene.
- **Generated, then checked.** One script writes all four files, and a
  test fails if a file differs from the script's output, so the sizes can't
  drift apart by hand-editing.

A first look (debug build, so only relative): stepping cost grew from
0.34 ms a tick at 50 objects to 1.48 ms at 500: ten times the objects,
about four times the cost, because the robot only touches a strip of the
field and resting objects sleep.

## A benchmark run (P8.2)

The live panel's timings are for watching; a benchmark is for comparing.
It controls everything that could blur the number:

- **A fixed workload.** The scenario's own drive, a fixed number of ticks.
- **One tick per frame.** In the window, the number of ticks per frame
  depends on how fast frames come (P1's fixed-step clock); a benchmark
  steps exactly once per frame so every frame does the same kind of work.
- **No vsync.** Waiting for the screen would make every frame 16.7 ms.
  The drawing benchmark draws into an offscreen framebuffer in a hidden
  window: nothing is swapped to a screen, so nothing waits.
- **Wait for the GPU.** OpenGL queues work and returns at once; `glFinish`
  after each frame makes the frame time include the GPU's work.
- **Warm-up dropped.** The first ticks are slower (cold caches, memory
  being allocated, the driver compiling shaders, the CPU raising its
  clock): the first 120 are run but not counted.
- **Only the step timed.** The benchmark calls `world.step` directly,
  without recording, replay checks or the scenario metrics, so it times
  the simulation and nothing else.
- **Two variants.** `--benchmark --headless` times the simulation alone;
  `--benchmark` adds drawing, so the difference is the cost of rendering.
- **Same result.** It prints the final state hash: the benchmark's world is
  exactly a normal run's.

A lesson from doing it: the same 500-object run measured 1.48 ms a tick
while the laptop was busy building, and 0.68 ms when it wasn't. Benchmarks
need a quiet machine and repeat runs (P8.5).

## Benchmark data as CSV (P8.3)

A summary hides the shape: one 30 ms hitch and a steady 1 ms look similar
as averages. So the benchmark writes **every measured frame** as a row of a
CSV file (comma-separated values: plain text any spreadsheet, Python or R
reads):

- **times** in milliseconds: total, simulation, broadphase, contact,
  render, export;
- **work counts**: active (awake) objects, candidate pairs, contacts,
  dirty map cells (Phase 9), draw calls;
- **context on every row**: scenario, seed, tick, engine, mode, build type
  and hardware, so rows from many runs can go in one table and still be
  told apart ("tidy data": one observation per row, every column a
  variable).

Times and counts side by side make cause visible: a slow frame with many
contacts is the solver; a slow frame with few is something else.

**CSV quoting.** A field holding a comma, a quote or a line break goes in
double quotes, with inner quotes doubled (RFC 4180): `"Apple M4, 10
cores"`.

## How to say it in an interview

- **Robotics/simulation:** "Each step's broadphase and contact phases are
  timed with RAII scoped timers on a monotonic clock, alongside the candidate
  and contact counts, so I can tell more work from slower work. Timing is
  write-only: the simulation never reads it, so determinism holds."
- **Game engines/graphics:** "Frame time in milliseconds, not FPS, with a
  graph and the worst frame over 4 seconds, because averages hide hitches.
  Render time is CPU submission only; for GPU time you need timer queries
  read back a frame or two later. Vsync explains the 16.7 ms floor."
- **C++/systems:** "A ring buffer of 240 samples: fixed memory, O(1) push,
  oldest overwritten. The timer adds in its destructor, so it is exception
  safe and can't be left running. `steady_clock`, never `system_clock`, for
  durations."
