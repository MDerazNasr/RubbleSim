# Project pitch

Rewritten with the learner at the end of each phase. Practise saying these out
loud; an interviewer will interrupt, so each version should survive follow-ups.

*Last updated: end of Phase 2. Draft by Claude; make it your own when you study.*

## 30 seconds

RubbleSim is a real-time C++20 simulation of a robot pushing through rubble:
boxes, planks and pipes that shift, jam and collapse. I'm building the systems
around the physics, not just the physics: collision detection with a spatial
hash, contact visualization, deterministic replay, profiling and export of
robot-style sensor maps. Today it runs deterministic, data-driven scenes: a
scenario file and a seed build the world, a fixed 120 Hz loop advances it, and
a keyboard-driven pusher moves through it, with or without a window.

## 2 minutes

RubbleSim simulates a robot pushing through rubble. The core library holds the
simulation and has no graphics in it, so it is unit tested and runs headless;
the app adds the window, input, renderer and an ImGui control panel. Data flows
one way: each frame the renderer gets a read-only snapshot of the world.

The world only changes in one function, `step(command)`, which advances exactly
one tick of 1/120 s. A fixed-timestep accumulator turns real frame times into
whole ticks, with a cap so a slow frame can't spiral. All changing state lives
in one plain struct, objects are trivially copyable and processed in id order,
and the only input is one command per tick, from the keyboard or a script. So
the same scenario, seed and commands give the same bytes; I test that the run is
identical at 30, 60 and 144 Hz, and that reset restores the exact start.

Scenes are JSON files, validated strictly with errors that name the exact
setting, and rubble is placed from the seed with my own SplitMix64 generator,
because standard distributions aren't portable across standard libraries. The
pusher is a kinematic body: driven by commands, with infinite mass so it will
shove debris once collisions arrive in the next phase.

## 10 minutes

*To be written at the end of Phase 3, once collision and physics exist.*
