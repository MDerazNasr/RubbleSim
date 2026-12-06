# Quiz: Phase 2 (world, pusher and config)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note.

Lessons: [P2.1](../lessons/P2.1-object-state.md) ·
[P2.2](../lessons/P2.2-world-class.md) ·
[P2.3](../lessons/P2.3-fixed-timestep-loop.md) ·
[P2.4](../lessons/P2.4-pause-and-step.md) ·
[P2.5](../lessons/P2.5-input-commands.md) ·
[P2.6](../lessons/P2.6-robot-pusher.md) ·
[P2.7](../lessons/P2.7-frame-snapshot.md) ·
[P2.8](../lessons/P2.8-scenario-loader.md) ·
[P2.9](../lessons/P2.9-seeded-generation.md) ·
[P2.10](../lessons/P2.10-imgui-panel.md) ·
[P2.11](../lessons/P2.11-command-line.md) ·
[P2.12](../lessons/P2.12-phase-2-tests.md) · Concept notes:
[simulation-loop.md](../concepts/simulation-loop.md),
[randomness-and-seeds.md](../concepts/randomness-and-seeds.md)

## P2.1 Object state

**Q2.1a** *Interview:* Why do physics engines store inverse mass?

> Impulses change velocity by impulse × (1 / mass), so storing the inverse saves
> divisions. Static objects get 0, which acts like infinite mass with no special
> case and no division by zero.

You:

**Q2.1b** What is sleeping, and why does it matter?

> Bodies that have been at rest for a while are skipped until something touches
> them. It saves work and stops tiny jitter in settled piles.

You:

**Q2.1c** *Interview:* What does trivially copyable mean, and why does RubbleSim
require it for `Object`?

> The type can be copied by copying its bytes: no pointers that need fixing, no
> custom copy code. Snapshots then copy the world with memcpy and hashes read
> its bytes. A static_assert stops the build if someone adds, say, a
> std::vector.

You:

**Q2.1d** Why do objects refer to each other by id rather than pointer?

> Ids stay valid when the vector grows or the world is copied, can be saved to a
> file, and keep the object plain data. Pointers would dangle or point into the
> old copy.

You:

**Q2.1e** Why does `Shape` live in `sim/` and not `rendering/`?

> The simulation needs it, and the core must not depend on rendering code. Data
> flows from simulation to renderer, so the renderer includes sim headers, not
> the other way round.

You:

## P2.2 World class `[core]`

**Q2.2a** *Interview:* What does it mean for a simulation to be deterministic,
and what breaks it?

> Same initial state and same inputs give identical results every run. Breakers:
> wall-clock time or frame time inside the step, unseeded randomness, iteration
> order that varies (unordered containers, threads), compiler options that
> change floating-point maths (fast-math, fused multiply-add).

You:

**Q2.2b** Why a fixed timestep instead of the frame time?

> Results would depend on frame rate, so no two runs match, and one long frame
> makes a huge step where objects pass through each other or explode. A fixed
> step behaves the same every run.

You:

**Q2.2c** Why is all changing state in one `WorldState` struct?

> Copying it is a complete snapshot and assigning it back is a restore. Anything
> kept elsewhere would be missed, so a restored world would drift.

You:

**Q2.2d** Why is `timestep` not part of `WorldState`?

> It never changes during a run; it is part of the setup. State is what changes
> from tick to tick.

You:

**Q2.2e** Why does an object's id equal its index, and what does that rule out?

> `objects()[id]` finds it instantly. It rules out deleting objects from the
> middle of the vector, which would shift indices; ids are never reused.

You:

**Q2.2f** Walk through `step` line by line.

> Loop over objects by reference in id order; skip static and sleeping ones; add
> velocity × timestep to the position; store the command; add one to the tick.

You:

**Q2.2g** *Interview:* 120 steps of 1/120 s at 1 m/s gives 0.99999 m. Is that a
determinism bug?

> No. Floating-point rounding makes it inexact, but the same operations in the
> same order give the same 0.99999 every run. Tests compare against hand values
> with a tolerance, and compare two runs exactly.

You:

**Q2.2h** What does `explicit` on the constructor prevent?

> Implicit conversion from float to World, such as `World w = 0.5F;` or passing
> a float where a World is expected.

You:

## P2.3 Fixed timestep loop `[core]`

**Q2.3a** *Interview:* Explain the fixed-timestep game loop with an accumulator.

> Each frame, add the real frame time to an accumulator. While it holds at least
> one timestep, subtract a timestep and run one simulation step. Draw. The
> leftover carries to the next frame, so simulation time tracks real time
> exactly while every step is the same size.

You:

**Q2.3b** A frame took 20 ms and the timestep is 8.33 ms. What happens?

> Two steps run (16.67 ms) and 3.33 ms stays in the accumulator for the next
> frame.

You:

**Q2.3c** *Interview:* What is the spiral of death and how do you prevent it?

> If steps take longer to compute than the time they represent, each frame owes
> more steps than the last and the app freezes. Cap the steps per frame (8 here)
> and drop the remaining backlog: the simulation briefly runs slower than real
> time but stays responsive.

You:

**Q2.3d** Why subtract the timestep instead of resetting the accumulator to
zero?

> Resetting throws away the leftover part of a step every frame. At 60 Hz with a
> 120 Hz step the simulation would run at half speed, and speed would depend on
> frame rate.

You:

**Q2.3e** Why is time accumulated in `double` and measured with `steady_clock`?

> double keeps precision when adding small numbers for hours; float would lose
> them. steady_clock never jumps when the system clock is changed, unlike
> system_clock.

You:

**Q2.3f** Why is `FixedStepClock` in the core and separate from `World`?

> It only turns seconds into a step count, so it can be unit tested with made-up
> frame times and no window. The world never reads a clock, which keeps it
> deterministic.

You:

**Q2.3g** *Interview:* What is render interpolation and when would you add it?

> Draw a blend of the previous and current states using the leftover fraction as
> the weight. It removes stutter when the frame rate isn't a multiple of the
> step rate (for example 144 Hz screens).

You:

## P2.4 Pause and single step

**Q2.4a** Why does pause act on ticks rather than stopping the whole frame loop?

> The camera and drawing keep working, so you can inspect a frozen scene. Pause
> is just running zero ticks, so the world needs no paused state and stays
> deterministic.

You:

**Q2.4b** What would go wrong if the clock kept banking time while paused?

> On unpause the backlog would be due at once: the scene would jump (by up to 8
> steps a frame because of the cap) instead of continuing smoothly.

You:

**Q2.4c** *Interview:* Why handle key presses with a callback instead of polling
the key state each frame?

> A tap shorter than a frame can be missed by polling. The callback records
> every press, so each tap acts exactly once. Held state, like a mouse button
> for orbiting, is still fine to poll.

You:

**Q2.4d** *Interview:* How would single-step help you debug a physics bug?

> Pause just before the bad moment and advance one tick at a time, watching
> positions and contacts change, so you see the exact tick where it goes wrong.
> Combined with determinism, the same tick misbehaves every run.

You:

## P2.5 Input commands

**Q2.5a** *Interview:* Why does the simulation take commands instead of reading
the keyboard?

> Commands are the only input, so live play, scripted tests and replays look
> identical to the world. Recording a live run's commands and playing them back
> reproduces it exactly (with determinism). It also keeps the core free of
> window code.

You:

**Q2.5b** *Interview:* Why must `InputSource` have a virtual destructor?

> The app deletes a KeyboardInput through a pointer to InputSource
> (unique_ptr<InputSource>). Without a virtual destructor that is undefined
> behaviour and the subclass's destructor would not run.

You:

**Q2.5c** What do `= 0`, `override` and `final` mean?

> = 0: pure virtual, subclasses must implement it and the base can't be created.
> override: the compiler checks it really overrides a base function. final: no
> further overriding or subclassing.

You:

**Q2.5d** How does `ScriptedInput` find the command for a tick, and how fast is
it?

> Keys are sorted by tick; std::upper_bound binary-searches for the first key
> after the tick, and the one before it is in force (empty before the first
> key). O(log n) per lookup.

You:

**Q2.5e** Why scale diagonal key moves?

> W + D gives (1, -1), length 1.41, so diagonal movement would be 41% faster.
> Dividing by the length keeps every direction at speed 1.

You:

## P2.6 Robot pusher

**Q2.6a** *Interview:* What is the difference between static, dynamic and
kinematic bodies?

> Static never moves (walls). Dynamic is moved by forces and collisions
> (rubble). Kinematic is moved by code, at a set velocity or position, and can't
> be pushed back: infinite mass, inverse mass 0 (the pusher, moving platforms).

You:

**Q2.6b** Why does the pusher have inverse mass 0?

> So the solver never changes its velocity: debris gets out of its way, like a
> moving wall. Its motion comes only from the commands.

You:

**Q2.6c** How is the speed capped, and why there?

> The move is shortened to length 1 before multiplying by maxSpeed, so no
> command, script or bug can exceed the top speed. Validating at the boundary
> protects everything after it.

You:

**Q2.6d** *Interview:* Why atan2 rather than atan for the heading?

> atan(y/x) loses which quadrant the direction is in and divides by zero when x
> is 0. atan2(y, x) uses both signs and returns the full -π to π range.

You:

**Q2.6e** Why does standing still keep the old heading?

> With no move there is no direction; atan2(0, 0) would snap the blade to a
> fixed angle. A small dead zone keeps the last heading.

You:

## P2.7 Frame snapshot

**Q2.7a** *Interview:* Why should the renderer get a read-only view of the
simulation?

> One-way data flow: drawing can never change the world, so it can't break
> determinism or replays, and other readers (recorder, HUD, exporters) use the
> same seam.

You:

**Q2.7b** What is `std::span`, and what does `std::span<const Object>`
guarantee?

> A non-owning view: a pointer plus a length over contiguous elements. With
> const elements, code holding it can read but not modify them; writing is a
> compile error.

You:

**Q2.7c** When does a `FrameSnapshot` become invalid, and why?

> When the world's object vector changes (a step that adds objects, addObject,
> restore), because the span points into it and the vector may reallocate. Take
> a fresh one each frame.

You:

**Q2.7d** *Interview:* View or copy for handing state to the renderer?
Trade-offs?

> A view costs nothing but must not outlive the next change, and simulation and
> rendering can't run at the same time. A copy (double buffering) costs memory
> and copying time but lets them run on separate threads.

You:

**Q2.7e** How was it shown that this refactor changed nothing visible?

> The picture after 300 ticks of the demo drive was compared before and after
> the change: every pixel identical.

You:

## P2.8 Scenario loader

**Q2.8a** *Interview:* Why load scenes from data files instead of code?

> No recompiling to change a scene; non-programmers can edit them; one binary
> runs many experiments; tests and benchmarks name a file; files can be
> versioned and shared. It is how engines handle levels and how robotics
> simulators handle worlds.

You:

**Q2.8b** Why are unknown keys errors instead of being ignored?

> A typo such as "gravty" would otherwise be silently ignored and the default
> used, so the run would quietly differ from what was intended. Rejecting it
> with the allowed list makes the mistake obvious.

You:

**Q2.8c** What makes a good error message for a config file?

> Which file, where in it (line and column, or a path such as /objects/1/size),
> what was expected and what was found. Then the user can fix it without reading
> code.

You:

**Q2.8d** Why separate `parseScenario` from `buildScene`?

> Parsing turns text into a plain struct and can be tested from strings;
> building turns the struct into a World. Steps in between (seeded generation,
> command-line overrides) can change the struct without touching either.

You:

**Q2.8e** *Interview:* When are exceptions a good fit for error handling, and
how are they used here?

> When errors are rare and detected far from where they can be handled. The
> reader throws ScenarioError deep inside; parseScenario adds the file name; the
> app catches it once, prints and exits. RAII means nothing needs manual cleanup
> on the way out.

You:

**Q2.8f** Why is nlohmann/json linked PRIVATE to the core?

> Only Scenario.cpp includes it and no core header exposes it, so code that uses
> the core doesn't need its headers and isn't slowed by them.

You:

## P2.9 Seeded generation

**Q2.9a** *Interview:* What is a seed, and why should a simulation's randomness
be seeded?

> The starting state of a pseudo-random generator; the same seed gives the same
> sequence. Seeding makes runs reproducible (a failing seed can be rerun), gives
> new variety by changing one number, and lets tests check exact results.

You:

**Q2.9b** *Interview:* Why not use `std::uniform_real_distribution` for
generation?

> The standard doesn't define exactly how distributions turn raw numbers into
> values, so libstdc++, libc++ and MSVC can give different results for the same
> seed. We convert bits to floats ourselves so the layout is the same
> everywhere.

You:

**Q2.9c** Why take the top 24 bits to make a float in [0, 1)?

> A float has 24 bits of precision, so every 24-bit value scaled by 2^-24 is
> represented exactly, with no rounding that could differ between machines.

You:

**Q2.9d** What is rejection sampling, and what is its weakness?

> Try a random candidate and reject it if it breaks a rule (overlap), retrying.
> Simple, but it slows down and fails as the area fills; we cap retries at 50
> and warn when objects don't fit.

You:

**Q2.9e** How do you find the floor footprint of a turned box?

> Its reach along a world axis is the sum over its own axes of |that axis's
> world component| × half-size: |R|·h. The result is a rectangle that contains
> the box at any turn.

You:

**Q2.9f** Why does the order of generation rules matter?

> Rules share one generator and one occupied list. Earlier rules take space
> first (big pieces should go first), and changing the order changes every later
> random draw and the layout.

You:

## P2.10 ImGui panel

**Q2.10a** *Interview:* What is the difference between immediate-mode and
retained-mode GUIs?

> Retained mode keeps widget objects between frames and sends events to
> callbacks (Qt, the web). Immediate mode describes the whole UI every frame
> with function calls that draw and return what was clicked (Dear ImGui): no
> widget state to sync, ideal for debug and tool UIs.

You:

**Q2.10b** Why does `drawControlPanel` return `PanelActions` instead of changing
the world?

> Separation: the panel only shows information and reports clicks; the app
> applies them through the same paths as the keys (PauseControl, resetScene).
> The panel can't break the simulation, and buttons and keys behave the same.

You:

**Q2.10c** How does the app stop a click on the panel from also orbiting the
camera?

> ImGui sets WantCaptureMouse when the mouse is over its windows; updateCamera
> ignores the mouse then.

You:

**Q2.10d** How does Reset work, and why is it so simple?

> It rebuilds the scene from the scenario (or the demo scene), back to tick 0.
> Scenes are data plus a seed, so rebuilding always gives the same starting
> world.

You:

**Q2.10e** Why add ImGui's include directories as SYSTEM?

> Compilers don't report warnings from system headers, so warnings inside
> ImGui's headers don't mix with ours and our zero-warning rule still means
> something.

You:

## P2.11 Command line

**Q2.11a** Why is the command line parsed into an `Options` struct before
anything runs?

> Parsing becomes a pure function (words in, options or an error out) that can
> be unit tested, and main only chooses what to do. All errors are found before
> any work starts.

You:

**Q2.11b** Why must `--seed 12abc` be an error rather than 12?

> Accepting part of a word hides typos: the user would silently get a different
> run than intended. std::from_chars reports where it stopped, so the whole word
> must be consumed.

You:

**Q2.11c** *Interview:* What do exit codes tell a script, and which does
RubbleSim use?

> Whether the program succeeded and why not, without reading its output: 0
> success, 1 the run failed (bad scenario file), 2 the command line was wrong.
> CI and shell scripts branch on them.

You:

**Q2.11d** *Interview:* What is a headless run and why is it valuable?

> Running the simulation with no window or GPU: it works on servers and CI, runs
> as fast as the CPU allows, and is what benchmarks and regression tests use. It
> is possible because the simulation core never depended on graphics.

You:

**Q2.11e** Why report simulated time and wall time separately?

> They measure different things: 600 ticks is always 5 simulated seconds, but
> how long the computer took to compute them varies by machine and build. The
> ratio is how many times faster than real time the simulation runs.

You:

## P2.12 Phase 2 tests

**Q2.12a** *Interview:* Why can `sizeof` a struct be bigger than the sum of its
members?

> Alignment: each member sits at an offset that is a multiple of its alignment,
> so the compiler inserts padding between members and at the end (the size is a
> multiple of the largest alignment).

You:

**Q2.12b** *Interview:* Why is it dangerous to hash or memcmp a struct's raw
bytes?

> Padding bytes are never written by the constructor and hold leftover memory,
> so two equal objects can differ byte for byte. Make padding explicit and zero
> it (or hash member by member); floats also have two zeros (+0, -0) and NaNs to
> think about.

You:

**Q2.12c** How does the padding test detect unset bytes?

> It default-constructs one Object in memory filled with 0x00 and one in memory
> filled with 0xFF. Members are set by the constructor; any byte that isn't
> keeps 0x00 in one and 0xFF in the other, so the bytes differ.

You:

**Q2.12d** Why did the earlier same-seed tests pass despite the padding bug?

> The leftover memory in the padding byte happened to be the same in both
> builds. A test that passes by luck proves nothing; the integration tests built
> worlds differently (copy vs rebuild) and exposed it.

You:

**Q2.12e** What does the frame-rate test prove, and why does it hold?

> That 30, 60 and 144 Hz displays give byte-identical worlds after 300 ticks.
> The world advances only in fixed ticks with one command per tick; frames only
> decide how many ticks run at once.

You:
