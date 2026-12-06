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

## P8.2 Benchmark mode

**Q8.2a** Why drop the first ticks (the warm-up)?

> They're slower for reasons unrelated to steady running: cold caches,
> first allocations, shader compilation in the driver, the CPU raising its
> clock speed.

You:

**Q8.2b** Why call glFinish after each drawn frame?

> OpenGL calls only queue work for the GPU; without waiting, the frame time
> measures queuing, not drawing.

You:

**Q8.2c** How does the drawing benchmark avoid vsync?

> It draws into its own offscreen framebuffer in a hidden window; nothing
> is swapped to the screen, so nothing waits for the display.

You:

**Q8.2d** Why one tick per frame?

> The live loop runs as many fixed ticks as real time demands, which
> varies with frame speed; one per frame keeps every frame's work the same.

You:

**Q8.2e** How do you know the benchmark measured the real simulation?

> It prints the final state hash, and a check compares it with a plain
> headless run of the same ticks.

You:

**Q8.2f** *Interview:* The same benchmark gave 1.48 ms one time and 0.68 ms
another. What do you do?

> Suspect the environment (other load, thermal throttling, power mode):
> run on a quiet machine, repeat, report the spread or percentiles, and
> record the hardware and build type with the numbers.

You:

## P8.3 CSV output

**Q8.3a** Why write every frame instead of just averages?

> Averages hide hitches and trends; per-frame rows allow percentiles,
> plots over time and matching slow frames to their work counts.

You:

**Q8.3b** Why repeat scenario, seed, build and hardware on every row?

> So rows from many runs can be combined in one table and still be told
> apart and grouped (tidy data).

You:

**Q8.3c** When must a CSV field be quoted, and how?

> When it holds a comma, a double quote or a line break: wrap it in double
> quotes and double any quote inside.

You:

**Q8.3d** How did the CSV close the gap left in P8.2?

> The render time is now written and checked: rows from a drawn run must
> have render time and draw calls, headless rows none, and total ≥
> simulation + render. A planted "render not timed" now fails.

You:

## P8.4 Summaries `[core]`

**Q8.4a** Compute the 95th percentile of 1, 2, 3, 4 by our definition.

> rank = 0.95 × (4 − 1) = 2.85; between v[2] = 3 and v[3] = 4, 85% of the
> way: 3.85.

You:

**Q8.4b** *Interview:* Why report p95 and not just the mean frame time?

> The mean hides the slow tail: a regular 30 ms hitch barely moves it. p95
> says how slow 1 frame in 20 is, which is what players notice.

You:

**Q8.4c** Frames take 1 ms and 3 ms. What's the FPS, and what's the wrong
answer?

> 2 frames in 4 ms = 500 fps. Averaging 1000 and 333 fps gives 667: rates
> average harmonically.

You:

**Q8.4d** Why are the parts (simulation, render) reported as means rather
than percentiles?

> Means add up (mean frame = mean simulation + mean render), percentiles
> don't: the p95 frame isn't the p95 simulation plus the p95 render.

You:

**Q8.4e** Why linear interpolation (type 7) rather than nearest rank?

> It's NumPy's and spreadsheets' default, so anyone can reproduce our
> numbers; nearest rank jumps in steps and with few values collapses to
> the maximum.

You:

**Q8.4f** How did the test prove the C++ percentiles are right?

> Hand-worked values (29, 48, 3.85), ends and medians, properties over
> random lists (within min and max, never falling as p rises, input not
> modified), and the benchmark check recomputes p50, p95, max and fps from
> the CSV with Python's statistics module and compares.

You:

**Q8.4g** *Interview:* Sorting costs O(n log n). How would you get one
percentile faster?

> std::nth_element: O(n) on average, partially orders around one position.
> For several percentiles of 1,200 values, one sort is simpler and fast.

You:

## P8.5 Run script

**Q8.5a** Why benchmark the Release build, not Debug?

> Debug builds skip optimisation and add checks; they can be several
> times slower and slow in different places, so they mislead about where
> time goes.

You:

**Q8.5b** Why run each benchmark three times?

> One run can be disturbed by other programs or throttling; repeats show
> the spread, and taking the median of runs ignores one bad run.

You:

**Q8.5c** How is the script itself tested without a 10-minute Release
run?

> RUBBLESIM_BIN points it at the debug build, with two sizes, two runs and
> 120 ticks; the check verifies one summary row per size, mode and run,
> matching the raw files, and that no temporary files are left.

You:

## P8.6 Fix the worst hotspot

**Q8.6a** *Interview:* Why can 500 small draw calls be slower than one big
one with the same triangles?

> Each call (and each uniform change) costs fixed CPU time in the driver
> to validate state and build commands; with small meshes that overhead
> dominates and the GPU waits for the CPU.

You:

**Q8.6b** What does glVertexAttribDivisor(location, 1) do?

> Makes that attribute advance once per instance instead of once per
> vertex, so each copy reads its own matrix and colour.

You:

**Q8.6c** Why does a mat4 attribute need four locations?

> An attribute location holds at most a vec4; a mat4 is four vec4
> columns, so it spans four consecutive locations.

You:

**Q8.6d** What must objects share to go in one instanced call?

> The mesh and all state that isn't per instance: here the texture and the
> tiling (and the shader).

You:

**Q8.6e** Why call glBufferData with new data each batch rather than
overwrite with glBufferSubData?

> Orphaning: the driver gives fresh storage, so the CPU doesn't wait for
> the GPU to finish reading the previous contents.

You:

**Q8.6f** How did you prove the change didn't alter the picture?

> Seven reference screenshots before and after compared byte for byte:
> identical. Plus the existing pixel checks.

You:

**Q8.6g** Why profile before changing anything?

> To change the thing that actually costs time: the profile showed 64% in
> glDrawElements and 20% in uniforms, so instancing was the right fix, not
> the physics.

You:

## P8.7 Record results

**Q8.7a** Why generate the README table instead of typing it?

> So it can't go stale or disagree with the data: one command rewrites
> it from summary.csv, and a test fails if they differ.

You:

**Q8.7b** Why the median of three runs in each cell?

> One disturbed run can't move it; the mean would be dragged by an
> outlier.

You:

**Q8.7c** *Interview:* Summarise your engine's performance in two
sentences.

> 500 objects simulate in 0.04 ms a step (about 24,000 steps a second) and
> draw in 0.44 ms a frame with 5 draw calls after instancing, on an Apple
> M4 in Release; even the worst frame is 0.8 ms, far inside a 60 fps budget.
> Profiling showed drawing was 96% of the frame before instancing.

You:
