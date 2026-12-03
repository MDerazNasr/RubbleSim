# Project pitch

Rewritten with the learner at the end of each phase. Practise saying these out
loud; an interviewer will interrupt, so each version should survive follow-ups.

*Last updated: end of Phase 1. Draft by Claude; make it your own when you study.*

## 30 seconds

RubbleSim is a real-time C++20 simulation of a robot pushing through rubble:
boxes, planks and pipes that shift, jam and collapse. I'm building the systems
around the physics, not just the physics: collision detection with a spatial
hash, contact visualization, deterministic replay, profiling and export of
robot-style sensor maps. Right now the 3D side works: a lit arena with an
orbit camera, drawn by a renderer that is separate from the simulation.

## 2 minutes

RubbleSim will simulate a robot pushing through rubble. I split it into two parts.
The core library holds the maths and simulation and has no graphics in it, so it
is unit tested without a window. The app holds the window, input and renderer.
Data only flows from the simulation to the renderer, which will let me run it
headless and replay it exactly.

So far I have the 3D scene. Shapes are generated in code as unit meshes, and each
object's transform becomes a T·R·S model matrix. An orbit camera gives the view
and perspective matrices. Lighting is one directional light with Lambert diffuse,
using the inverse transpose for normals because objects are scaled unevenly. GPU
resources are owned by move-only RAII classes.

I check pictures automatically: the app draws a frame offscreen and a test
compares chosen pixels with values worked out independently. My first version of
that test passed a broken picture because it only checked for errors, which taught
me to test the result. Next come the simulated world, then collision and physics.

## 10 minutes

*To be written at the end of Phase 3, once collision and physics exist.*
