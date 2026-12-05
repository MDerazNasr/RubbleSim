# Debug drawing

Used in: P5.1 and all of Phase 5. Builds on
[camera-and-projection.md](camera-and-projection.md) and
[lighting.md](lighting.md).

A physics bug is usually invisible in numbers: a contact normal pointing the
wrong way, an object asleep that shouldn't be. **Debug drawing** puts the
simulation's hidden data on screen as simple lines: boxes, arrows, points.
Every game engine and robotics simulator has one (Unity's `Debug.DrawLine`,
Unreal's `DrawDebugLine`, MuJoCo's own visualiser, RViz markers in ROS).

## 1. Immediate-mode API, batched drawing

Code anywhere says "draw a line from A to B in red, this frame". That is an
**immediate-mode** interface: nothing is kept between frames, so the debug
view always shows the current state and nobody has to delete old lines.

Drawing each line with its own call to the GPU would be slow: every **draw
call** costs CPU time for the driver to check and send state, often more
than the drawing itself. So the lines are **batched**: collected into one
array during the frame, uploaded to the GPU once, and drawn with **one**
draw call. 10,000 lines cost about the same as 10.

## 2. Getting data to the GPU: buffers

The GPU draws from its own memory. A **vertex buffer** is a block of GPU
memory holding vertices; a **vertex array object** (VAO) remembers how to
read them (attribute 0 = 3 floats of position, attribute 1 = 3 floats of
colour, each vertex 24 bytes apart: the *stride*).

- Meshes that never change are uploaded once (`GL_STATIC_DRAW`).
- Debug lines change every frame (`GL_DYNAMIC_DRAW`): RubbleSim keeps one
  buffer, refills it with `glBufferSubData` each frame, and only
  reallocates when it is too small, doubling its size so it settles after
  a few frames (the same idea as `std::vector`'s growth).

## 3. Lines on a real GPU

- `GL_LINES` draws every pair of vertices as a segment.
- **Line width:** OpenGL's core profile on macOS supports only 1-pixel
  lines; `glLineWidth` above 1 is an error there. Thick lines need
  triangles (a quad per line facing the camera), which engines do when
  lines must be readable.
- **Unlit:** a line has no surface to face a light, so it is drawn in its
  exact colour. Useful for tests: the pixel is exactly that colour.

## 4. In the scene or on top?

- **With the depth test** (RubbleSim's choice), lines are hidden behind
  objects in front of them, so you can see what is inside or behind what.
- **Without it** (an "x-ray" overlay), lines always show, which helps for
  things inside objects but makes it hard to tell front from back.

Engines often offer both. **Z-fighting:** a line exactly on a surface (the
axes on the floor, a box's bounds on its own faces) has the same depth as
the surface, and rounding decides pixel by pixel which wins, so it breaks
up or flickers. Fixes: lift it (the axes, 1 cm), or a **depth bias**.
RubbleSim's debug shader moves every line end 0.3% of the way towards the
camera along its line of sight (P5.2): it lands on the same pixel, so the
picture doesn't shift, but just in front of the surface. (`glPolygonOffset`
does this for triangles but not lines.) Without it, wall bounds lost half
their pixels, and one edge vanished completely.

## 5. Bounding boxes and the true shape

An object's **bounds** (AABB) are the box the engine uses to decide what
might touch. How tight they are depends on the engine:

- The box engine collides everything *as* the AABB of its turned box, so
  that box is exact for it.
- MuJoCo collides true shapes. A turned ball's "turned cube" box is up to
  1.7 times too wide, so MuJoCo's bounds come from the shape: a ball is
  centre ± radius; a cylinder or capsule reaches, along each world axis,
  half its length × how much its own axis points that way, plus its radius
  × how much its round cross-section spreads that way.

## How to say it in an interview

- **Game engines/graphics:** "An immediate-mode debug-draw API: lines
  collected from anywhere in the frame into one CPU array, one
  `glBufferSubData` upload into a grow-only dynamic buffer, one
  `glDrawArrays(GL_LINES)`. Draw calls, not vertices, are the cost."
- **Robotics/simulation:** "Like RViz markers or MuJoCo's contact
  visualisation: I draw contacts, normals and sleep states so I can see why
  something happened while single-stepping."
- **C++:** "The line collector has no OpenGL in it, so it is unit tested;
  the GPU buffer is an RAII class, movable not copyable, like the meshes."
