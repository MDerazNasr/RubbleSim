# The simulation loop

Used in: P2.2 (world), P2.3 (fixed timestep loop), P2.4 (pause and step), Phase 6
(replay). The most important idea in Phase 2.

## The problem

A simulation moves things forward in time. A computer can't do that
continuously; it jumps forward in small steps, computing each step from the one
before. How big the steps are, and who decides when to take one, determines
whether the simulation is **stable** and **repeatable**.

## State and step

Split the program into:

- **State**: every number that changes over time (positions, velocities, tick
  count). In RubbleSim: `WorldState`.
- **Step**: a function that turns the state at one moment into the state one
  timestep later, given that moment's input: `state(n+1) = step(state(n), command(n))`.

If `step` depends on nothing else (no clock, no unseeded randomness, no order
that varies), then the same starting state and the same commands give the same
result **every time**. That is **determinism**, and it is what makes replays,
bug reproduction and regression tests possible.

## Ticks

One step is a **tick**. RubbleSim takes 120 per simulated second: the timestep
is 1/120 s ≈ 8.3 ms. The tick number is the simulation's clock: "the stack fell
at tick 1,804" means the same thing on every run, while "at 15.03 s of wall-clock
time" does not.

## Why a fixed timestep

Games often step by however long the last frame took (a **variable timestep**).
Then:

- Results depend on frame rate: a fast and a slow machine simulate different
  worlds, and no two runs match.
- A long frame (say 200 ms while a window is dragged) makes one huge step:
  objects jump through each other and stacks explode.

With a fixed step, every step is the same size, so physics behaves the same on
every run. P2.3 decouples it from the frame rate with an **accumulator**.

## Moving things: integration

The simplest step moves each object by its velocity: `position += velocity × dt`.
This is **Euler integration**. Phase 3 adds forces: change velocity by
acceleration first, then move by the new velocity (**semi-implicit Euler**),
which is far more stable than the reverse order. Details in
[integration.md](integration.md).

Floating-point note: 120 steps of 1/120 s at 1 m/s gives 0.99999… m, not exactly
1. Tests compare with a tolerance. But two runs give the **same** 0.99999…,
because the same operations happen in the same order. Determinism is about
repeating, not about being exact.

## Snapshots

If all changing state is in one value, a snapshot is a copy and a restore is an
assignment. Rewinding, keyframes for replay scrubbing (P6.6) and "reset the
scenario" all reduce to this.

## Animation on top of the simulation (P7.8)

The robot's walking and leaning are **animation**, not simulation: they're
worked out from the simulation's results (the blade's velocity, whether it
touches something) every frame, and nothing in the simulation reads them
back. That keeps replays and hashes untouched.

Two rules make animation behave:

- **Advance by elapsed time, not by frames.** The legs' phase moves on by
  `π × speed / step length × seconds`: at 30 or 144 frames a second the
  robot takes the same number of steps per metre.
- **Ease towards targets frame-rate independently.** Moving a value a fixed
  fraction of the way each frame (`v += (target − v) × 0.1`) is faster at
  higher frame rates. Instead use `v += (target − v) × (1 − e^(−rate × dt))`:
  after t seconds the remaining gap is `e^(−rate × t)` however t was split
  into frames, because e^(−a) × e^(−b) = e^(−(a+b)). This is exponential
  smoothing, the same maths as a first-order low-pass filter.

In screenshots and clips the animation advances a tick at a time with the
simulation's timestep, so a picture of tick 300 always shows the same pose.

## How to say it in an interview

> "The world only changes in `step(command)`, which advances exactly one fixed
> timestep of 1/120 s. All mutable state lives in one copyable struct, objects are
> processed in id order, and there's no wall-clock time or unseeded randomness
> inside, so the same initial state and command stream reproduce the same bytes.
> That gives me deterministic replay, snapshots by copy, and tests that compare
> two runs bit for bit."

Robotics angle: the same discipline appears in simulators such as Gazebo and
MuJoCo (fixed physics step, simulation time separate from wall time) and in
control loops that run at a fixed rate.
