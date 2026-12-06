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

Engines often offer both, and since P5.3 RubbleSim does too: each line
goes into a **layer**. The scene layer is drawn with the depth test; the
on-top layer is drawn after it with the depth test switched off
(`glDisable(GL_DEPTH_TEST)`), so it shows through everything. Contacts use
it, because the contact between two stacked crates is inside both of them.
Order matters: on-top lines must be drawn last, or later drawing would
cover them.

**Z-fighting:** a line exactly on a surface (the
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

## 6. Drawing a contact

A contact is a point, a normal (unit vector from the pair's first object
towards the second) and a strength (the impulse the solver gave it, in
newton-seconds). RubbleSim draws a small white cross at the point and an
orange arrow along the normal. The arrow's length is
`0.05 + 0.1 * sqrt(strength)` metres, at most 1 m:

- The **square root** squeezes a huge range into a readable one: a resting
  crate's contact (about 1.6 N·s a step) and a crash 100 times stronger
  differ by 10 times in growth, not 100.
- The **5 cm minimum** keeps a contact that does no work visible.

An arrowhead is two short lines back from the tip, splayed sideways. To get
"sideways", take the cross product of the arrow with any direction not
parallel to it (straight up, or x if the arrow is vertical: the cross
product of parallel vectors is zero).

## 7. Drawing a velocity

Each moving object gets an arrow from its centre along its velocity. Its
length is the distance it would travel in half a second, so the tip is a
small prediction: "it will be here in 0.5 s". This one is linear (unlike
contact strength, P5.3): speeds in a pile only range from zero to a few
metres per second, and a length you can read as a distance is more useful.

Turning a velocity into a direction means dividing by its length. Near zero
that is noise, and at zero it is a division by zero, so objects slower than
1 cm/s get no arrow. Asleep and static objects are skipped: they don't move.

## 8. Drawing the broadphase

The spatial hash (P3.11) can be drawn too: one wireframe cube per cell that
held an object in the last step, brighter where two or more objects shared
it. That is a picture of the broadphase's work: dim cells cost one entry
each, bright cells are where objects get compared. It makes the cell-size
trade-off visible: small cells, each object spans many; large cells, many
objects crowd into each and get compared for nothing.

## 9. The contact graph and the contact list

Each contact can also be drawn as a link between the two objects: a line
from one object's centre through the contact point to the other's. Following
the links shows what touches what, and chains of links are the touching
groups ("islands", see [islands-and-union-find.md](islands-and-union-find.md)).
Walls and the floor are big, so their end of the link stops at the contact
point instead of running to a centre metres away.

The control panel lists the same contacts as a table (pair, normal, depth,
push). It only lays out the rows on screen (Dear ImGui's list clipper), so a
list of thousands costs no more than a dozen.

## 10. Trails: history outside the simulation

A trail shows where an object has been: a line through its last positions,
fading with age. The world only knows the present, so the history is kept
**beside** it, by the app: a small buffer per object, fed with each frame,
holding a sample every few ticks for the last two seconds.

- **Sample by simulation tick, not by frame.** At 60 or 144 frames a second
  the trail must look the same, so a sample is taken when 4 ticks have
  passed, however many frames that took.
- **Bounded memory:** old samples drop off the front (a deque, or a ring
  buffer), so memory never grows.
- **Resets:** if the tick goes backwards, the scene was reset; the trails
  start again rather than joining the old path to the new one.
- **Fade:** each segment's colour is mixed from bright to dim by its age,
  which shows the direction of travel in a still picture.

## 11. Switching overlays

With everything on, a busy scene is unreadable, so each overlay can be
switched on and off: number keys 1 to 8, a checkbox each in the panel, and
`--show NAME` / `--hide NAME` on the command line (so scripted screenshots
and tests can choose). One table lists every overlay with its name, title,
key and starting state, and the keys, panel and command line all read it,
so adding an overlay means adding one row. Off means not built at all: no
lines collected, nothing uploaded.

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
