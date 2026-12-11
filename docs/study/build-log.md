# Build log

One entry per task, newest last: what was added in plain English, with a demo.
The dashboard shows the last entry at the top. Each `![caption](demos/...)` line
becomes a picture there.

## P1.6 Draw a 3D cube

RubbleSim now draws a real 3D cube instead of a flat triangle. The computer works
out where the cube is, where you are looking from, and how to flatten that onto
the screen. It also remembers how far away each pixel is, so the front of the
cube hides the back.

**Try it:** `./build/rubblesim` opens the window.

![The cube, seen from above and to the right](demos/P1.6-cube.png)
![The same cube with depth testing off: the far sides wrongly cover the near ones](demos/P1.6-depth-test-off.png)

## P1.7 Camera controls

You can now move around the scene with the mouse. Drag to circle the cube, drag
with the right button to slide the view, and scroll to move closer or further
away. The view stops before it flips over the top.

**Try it:** `./build/rubblesim`. Left drag orbits, right drag (or Shift + left
drag) pans, and scrolling zooms.

Animation: [P1.7-orbit.gif](demos/P1.7-orbit.gif) circles the cube.

![Circled round to another side of the cube](demos/P1.7-orbit.png)
![Zoomed in close](demos/P1.7-zoom.png)

## P1.8 Basic lighting

Objects now have their own colour and are lit by a light like the sun. Faces
turned towards it are brighter, and faces turned away stay dim instead of black.
There is also a blue plank: it is the same cube shape, stretched and tilted.

**Try it:** `./build/rubblesim`, then drag to circle round and see the shaded sides.

![Clip: circling the scene](demos/P1.8-lighting.gif)
![With the light: every face has its own shade](demos/P1.8-lighting.png)
![Without the directional light: the shapes turn into flat blobs](demos/P1.8-ambient-only.png)

## P1.9 Floor grid

There is now a floor: a grid of lines, one metre apart, 20 metres across. The
cube sits on it, so you can judge where things are and how big they are. The plank
still hangs in the air because there is no gravity until Phase 3.

**Try it:** `./build/rubblesim`, then drag to circle and scroll to zoom.

![Clip: circling the scene](demos/P1.9-floor-grid.gif)
![The cube on the floor grid; each square is one metre](demos/P1.9-floor-grid.png)

## P1.10 Cylinder shape

The scene can now have round things: a grey pipe lying down and a red drum
standing up. Both are the same cylinder shape, stretched and turned. It is really
made of 32 flat strips, but the lighting is blended so it looks smooth.

**Try it:** `./build/rubblesim`, then drag to circle and scroll to zoom.

![Clip: circling the boxes, pipe and drum](demos/P1.10-cylinders.gif)
![A pipe, a plank, a cube and a drum on the floor grid](demos/P1.10-cylinders.png)

## P1.11 Renderer class

The drawing code now lives in its own part, which draws whatever list of objects
it is given. The simulation in Phase 2 will hand it that list. The scene also has
a solid floor and four walls, so it looks like an arena.

**Try it:** `./build/rubblesim`, then drag to circle and scroll to zoom.

![Clip: circling the arena](demos/P1.11-arena.gif)
![The arena: floor, walls, crate, plank, pipe and drum](demos/P1.11-arena.png)

## P2.1 Object state

Each object in the simulation now has a record of the facts physics will need:
what shape it is, where it is, how fast it moves, how heavy, slippery and bouncy
it is, whether it is fixed in place (like a wall), and whether it is resting.
Nothing changes on screen yet; the next tasks use these records to build the world.

**Example:** a wall is marked "fixed", so later pushes can't move it, however
hard. The new checks running:

```text
TEST CASE:  A new object is a dynamic, awake 1 kg box at rest
TEST CASE:  Inverse mass is 1 / mass for dynamic objects
TEST CASE:  Static objects and objects without mass can't be moved
TEST CASE:  Copying an object's bytes gives an identical object
```

## P2.2 World

There is now a simulated world. It holds all the objects and a clock that counts
steps ("ticks"), 120 per second. Each step moves things forward by exactly the
same small amount of time, so running the same thing twice gives exactly the same
result, down to the last digit. That is what will make replays possible.

**Example:** a headless run (no window) with a box sliding at 1 m/s towards a
fixed wall. The box moves half a metre every 60 ticks; the wall never moves.
They don't collide yet: that's Phase 3.

```text
tick   time (s)   box x (m)   wall x (m)
   0       0.00      0.0000       5.0000
  60       0.50      0.5000       5.0000
 120       1.00      1.0000       5.0000
 180       1.50      1.5000       5.0000
 240       2.00      2.0000       5.0000
 300       2.50      2.5000       5.0000
 360       3.00      3.0000       5.0000
```

## P2.3 Fixed timestep loop

The arena is now drawn from the simulated world, so things move. Your screen
redraws at its own speed (about 60 times a second), but the world always steps
exactly 120 times per second of real time. A small "time bank" holds the leftover
time between frames so nothing is lost, and after a long freeze the world
catches up a little and moves on instead of locking up.

The plank, pipe and drum now slide slowly (the crate stays put). They will pass
through the walls after about ten seconds: collisions come in Phase 3.

![Three seconds of the world running: plank, pipe and drum slide](demos/P2.3-sliding.gif)
![After 3 seconds (360 ticks)](demos/P2.3-after-3s.png)

Try it live: `./build/rubblesim`

## P2.4 Pause and single step

You can now freeze the simulation with **Space** and, while frozen, move it
forward one tick at a time with **N**. The camera still works while paused, so
you can look around a frozen scene. Unpausing carries on smoothly instead of
jumping ahead by the time spent paused. This will be our main tool for watching
collisions closely in Phase 3.

The clip runs for 1.5 seconds, then pauses: everything stops.

![Running, then paused](demos/P2.4-run-then-pause.gif)

A single tick moves things only a few millimetres, too small to see, so here is
the frame loop itself with a box sliding at 1 m/s:

```text
frame  key     state    ticks run  tick  box x (m)
    1          running          1     1     0.0083
    2          running          2     3     0.0250
    3  Space   paused           0     3     0.0250
    4          paused           0     3     0.0250
    5          paused           0     3     0.0250
    6  N       paused           1     4     0.0333
    7  N       paused           1     5     0.0417
    8          paused           0     5     0.0417
    9  Space   running          2     7     0.0583
```

Try it live: `./build/rubblesim`, then Space and N.

## P2.5 Input commands

The simulation now gets its controls as simple instructions ("move the pusher
this way at this tick") rather than reading the keyboard. Instructions can come
from the keyboard (W A S D or the arrow keys) or from a prepared script, and the
simulation can't tell which. That is what will make replays work later: record
the instructions, play them back, same result.

Nothing moves on screen yet: the pusher those keys will drive arrives in the
next task. Here a script says "forward for 1 s, right for 1 s, then stop", and
the world records what it received each tick:

```text
tick   command received (x, z)
   0   ( 0.0, -1.0)
  60   ( 0.0, -1.0)
 120   ( 1.0,  0.0)
 180   ( 1.0,  0.0)
 240   ( 0.0,  0.0)
 300   ( 0.0,  0.0)
```

## P2.6 Robot pusher

The robot is here: a yellow blade you drive with **W A S D** or the arrow keys.
It goes up to 2 metres per second (no command can make it faster) and turns to
face the way it's going. Nothing can push it back, a bit like a moving wall.
It drives straight through objects for now: collisions come in Phase 3.

The clip follows a scripted drive: forward, right, forward, then diagonally back.

![The pusher on a scripted drive](demos/P2.6-pusher-drive.gif)
![After 2.5 seconds of driving](demos/P2.6-pusher.png)

Try it live: `./build/rubblesim`, then drive with W A S D (Space pauses).

## P2.7 Frame snapshot

Behind the scenes, the part that draws the picture can now only **look at** the
simulation, never change it. Each frame the simulation hands over a read-only
"snapshot" of where everything is. This keeps drawing from ever affecting the
simulation, which will matter for recording and replays.

You can see one new thing live: the window title now shows the tick, the
simulated time and whether it's paused (`RubbleSim | tick 1234 | 10.3 s | paused`).

**Demo:** the picture after 2.5 seconds of the demo drive is pixel for pixel
identical to the one before this change, so nothing that you see broke:

![Identical to P2.6 after the change](demos/P2.7-after.png)

And if drawing code tries to move an object, the program refuses to build:

```text
error: cannot assign to return value because function 'operator[]' returns a const value
```

Try it live: `./build/rubblesim` and watch the window title.

## P2.8 Scenario loader

Scenes now come from settings files instead of being written into the program.
The first real one is a **blocked doorway**: a wall splits the arena in two, and
the only way through is filled with rubble (crates, a plank, a pipe, a drum).
The yellow pusher waits in front. Changing a scene now means editing a text
file, with no rebuilding.

![The blocked doorway](demos/P2.8-doorway.png)
![Close up on the rubble](demos/P2.8-doorway-close.png)
![Around the doorway](demos/P2.8-doorway-orbit.gif)

If a file has a mistake, it says exactly what and where instead of starting:

```text
bad.json: /objects/0/size: expected 3 numbers [..], got array [1,1]
bad2.json: /gravty: unknown setting (allowed: name, seed, steps_per_second, ...)
bad3.json: not valid JSON: parse error at line 4, column 1: ...
```

Try it live: `./build/rubblesim --scenario configs/blocked_doorway.json`, then
drive with W A S D (it still passes through the rubble until Phase 3).

## P2.9 Seeded generation

A scenario can now ask for things like "12 pieces of rubble in this area", and
a **seed** number decides their sizes, turns, colours and spots. The same seed
always gives exactly the same scene; a different seed gives a fresh one. Pieces
never start overlapping each other or the hand-placed rubble.

The doorway now has 2 extra crates behind the wall, plus 2 planks and 12 chunks
of rubble in front. Left: seed 42 (the file's). Right: seed 7, same file
otherwise.

![Seed 42 on the left, seed 7 on the right](demos/P2.9-two-seeds.png)
![Around the doorway, seed 42](demos/P2.9-doorway-orbit.gif)

If an area is too crowded, it places what fits and says so (seeds 3 and 99 fit
11 of the 12 rubble pieces):

```text
configs/blocked_doorway.json: warning: placed 11 of 12 rubble: no room left in the area
```

Try it live: `./build/rubblesim --scenario configs/blocked_doorway.json`

## P2.10 Control panel

There's now a small panel in the top-left of the window. It shows the scene's
name, the tick, the simulated time, how many objects there are and the frame
rate. Buttons pause, step and reset the scene (reset rebuilds it exactly as it
started), and camera buttons jump to the views saved in the scene file, plus a
view from straight above. A reminder of the keys sits at the bottom.

![The control panel over the blocked doorway](demos/P2.10-panel.png)
![The panel counting ticks while the pusher drives](demos/P2.10-panel-running.gif)

(In these pictures the frame rate is a placeholder, about 118, because no real
frames ran; live it shows your screen's real rate.)

Try it live: `./build/rubblesim --scenario configs/blocked_doorway.json`, then
click the buttons. **R** also resets.

## P2.11 Command line

The program now has proper start-up options: which scenario, which seed, how
many ticks, and **headless** mode, which runs the simulation with no window at
all and prints a summary. That's what benchmarks and automatic checks will use
later. Mistyped options get a clear message instead of being ignored.

**Demo:** 5 simulated seconds of the doorway, with no window, take well under a
millisecond (there are no collisions to compute yet). The pusher follows the
demo drive, which takes it out through the front wall: walls stop nothing until
Phase 3.

```text
$ ./build/rubblesim --scenario configs/blocked_doorway.json --headless --ticks 600
Loaded scenario "Blocked doorway" (30 objects)
scenario   Blocked doorway
seed       42
objects    30
ticks      600 (5.00 s simulated)
wall time  0.65 ms (916614 ticks per second)
pusher at  (-2.743, 0.250, 5.243)
```

Mistakes are caught before anything runs:

```text
$ ./build/rubblesim --headless
rubblesim: --headless needs --ticks N: how long to run
exit 2

$ ./build/rubblesim --seeed 4
rubblesim: unknown option '--seeed'
```

```text
$ ./build/rubblesim --help
usage: rubblesim [options]

  --scenario FILE      load a scenario (default: the demo scene)
  --seed N             use this seed instead of the scenario's
  --headless           run without a window; needs --ticks
  --ticks N            how many ticks to run (headless), or to run
                       before a screenshot
  --screenshot FILE    draw one frame offscreen to FILE (.ppm)
  --view YAW PITCH D   screenshot camera: degrees, degrees, metres
  --panel              draw the control panel in the screenshot
  -h, --help           show this help
```

## P2.12 Phase 2 tests (end of Phase 2)

The last Phase 2 task: tests that use everything together, the way the app does.
They check the phase's goal: load the doorway, drive the pusher, reset, and get
back exactly the starting scene, down to the last byte.

**Same run, any screen speed:** the same driving on a slow (30 Hz), normal
(60 Hz) and fast (144 Hz) screen ends in exactly the same place:

```text
display   frames   ticks   pusher x     pusher z
  30 Hz      76     300   1.8333323    2.0000014
  60 Hz     151     300   1.8333323    2.0000014
 144 Hz     361     300   1.8333323    2.0000014
```

**What the tests caught:** a hidden flaw. Each object had one spare byte the
computer slipped in for alignment and never cleared, so two identical scenes
could look different to a byte-by-byte check. Replays in Phase 6 compare exactly
that way, so this would have caused false "replay doesn't match" errors later.
Fixed, and a test now guards against it.

**Phase 2 is complete:** scenes from files, seeded rubble, a fixed-rate
repeatable world, a drivable pusher, pause/step/reset, a control panel and
headless runs.

Try it live: `./build/rubblesim --scenario configs/blocked_doorway.json`

## P3.1 AABB type (start of Phase 3: collisions)

Phase 3 makes things collide. The first piece is the **bounding box**: for each
object, the smallest upright box (never turned) that fits all of it. Checking
whether two such boxes overlap takes just six comparisons, so the world can test
thousands of pairs every tick. RubbleSim also uses these boxes as the collision
shape itself. Boxes that only touch count as overlapping, so a box resting on the
floor is never treated as floating.

**Demo:** the doorway scene from above. Each object is filled in, and its
bounding box is the dashed outline. Turned objects get bigger boxes than
themselves. Red outlines mark the 4 pairs whose boxes overlap even though the
objects don't actually touch: once collisions arrive, these will be nudged
apart at the start.

![The doorway from above: objects and their bounding boxes](demos/P3.1-doorway-aabbs.png)

**Tests:** 8 new tests, including 200 random turns checked against the box's
real corners. 116 tests in all pass. Four planted bugs were each caught.

Nothing new on screen in the app yet: try it live in P3.2, when gravity arrives.

## P3.2 Gravity and integration

Things now fall. Every tick, gravity speeds each loose object up a little, a
tiny bit of "air resistance" slows it, and then it moves. When an object reaches
the floor it stops falling and stays put, without shaking. Heavy and light
objects fall at the same speed, as in real life. The pusher is unaffected: it
goes only where it's driven. Objects still pass through each other and through
the walls; that's next.

**Demo:** a new test scene, `configs/drop_test.json`. A light and a heavy crate
from 3 m land together; lower objects land first; the tilted blue plank keeps
its tilt (objects don't rotate in this version) and rests on its lowest corner.

![Clip: five objects dropped from different heights](demos/P3.2-drop-test.gif)
![A quarter of a second in: everything falling](demos/P3.2-drop-30.png)
![Three seconds in: everything resting on the floor](demos/P3.2-drop-360.png)

In the usual demo scene, the tilted blue plank that used to hang in the air now
drops to the floor:

![Clip: the demo scene, the plank drops](demos/P3.2-demo-scene.gif)

**Tests:** 13 new tests (129 in all), all passing. Six planted bugs were each
caught. One real slip was caught too: the formatting check skipped new files, so
P3.1's test file had gone in untidy. The check now covers new files.

**Try it live:** `./build/rubblesim --scenario configs/drop_test.json` (press R
to drop them again).

## P3.3 Brute-force pairs

The world can now list which pairs of objects might be touching: every pair
whose bounding boxes overlap. It simply checks every object against every other
one. Pairs that could never matter are skipped: a wall against a wall, or the
pusher against a wall (neither can be pushed). This list is what the next tasks
turn into real collisions.

**Demo 1, the doorway:** the pusher drives straight at the doorway. Pairs it is
in appear as it reaches the rubble and vanish once it has passed (it still goes
through everything: no collision response yet).

```text
tick  time   pusher z  pairs  pusher pairs
   0  0.00 s     3.50      4      0
  90  0.75 s     2.00      6      2
 150  1.25 s     1.00      6      2
 180  1.50 s     0.50      7      3
 210  1.75 s     0.00      5      1
 240  2.00 s    -0.50      4      0
```

The 4 pairs that never go away are the rubble pieces whose boxes overlap from
the start (seen in P3.1).

**Demo 2, why this is only the reference:** checking every pair gets slow fast.
Twice the objects take four times as long; 4,000 objects take 53 ms, six times a
whole tick. P3.11 adds a faster method, and this simple one stays to check that
the fast one finds exactly the same pairs.

![Time to find pairs as the scene grows](demos/P3.3-brute-force-cost.png)

**Tests:** 8 new tests (137 in all), all passing. Four planted bugs were each
caught.

## P3.4 Contact generation

For every pair of objects whose boxes overlap, the simulation now works out
**how** they touch: which way to push them apart (the "normal"), how far they
overlap (the "depth"), and where they touch (the "contact point"). It picks the
shortest way out. A box that sank 5 mm into the one below gets pushed straight
up by 5 mm, not sideways by half a metre. Nothing reacts to these yet; the next
task does that.

**Demo:** the pusher driven 1.5 s into the doorway rubble (it still passes
through everything). Each black dot is a contact point, each red arrow the
direction to push, and the label the overlap. A red ring means "push upwards":
a flat plank under the tall pusher is quickest to separate vertically. Depths
here reach 12 cm only because nothing reacts yet; once the next task resolves
contacts every tick, overlaps stay around a centimetre.

![Doorway from above: contacts while the pusher drives through](demos/P3.4-doorway-contacts.png)

**Tests:** 11 new tests (148 in all), all passing. **A real bug was caught:**
the first version measured the overlap the obvious way, by the width of the
shared region. That is wrong when one box sits entirely inside another along
some direction. The hand-written examples all passed; a randomized test with 500
random pairs failed 24 times and found it. Fixed. Four planted bugs were each
caught.

## P3.5 Impulse solver (things collide)

Objects now react to each other. Every tick the world finds what is touching
and gives each pair a push to stop them moving into each other. Heavier objects
push lighter ones harder, walls and the pusher never give way, and bouncy
objects bounce. Boxes dropped on boxes stay stacked.

**Demo:** a new test scene, `configs/collision_test.json`. The pusher shoves a
crate into a second crate; three crates fall onto each other and form a stack;
a bouncy red drum bounces on the floor. There is no friction yet, so pushed
crates slide on as if on ice (P3.7 fixes that).

![Clip: pusher, falling stack and bouncing drum](demos/P3.5-collisions.gif)
![After 3 seconds: the stack holds](demos/P3.5-collisions-3s.png)

The doorway with collisions: the pusher now shoves the rubble instead of
passing through it.

![Clip: the doorway, rubble pushed aside](demos/P3.5-doorway.gif)

**A problem found and fixed:** the first version made a stack of 5 boxes sink
into itself by 70 cm in 10 seconds, because each tick rebuilt the support from
scratch. The standard fix is to start each tick from the pushes of the last
one ("warm starting"). Now the stack sinks 1.6 mm in 10 s, and P3.6 will remove
even that.

```text
5-box stack, 10 s     without warm start    with warm start
8 passes per tick          702 mm               1.6 mm
```

**Tests:** 16 new tests (164 in all), all passing, including momentum being
conserved over 200 random collisions. Six planted bugs were each caught.

**Try it live:** `./build/rubblesim --scenario configs/collision_test.json`,
then drive with WASD or the arrow keys.

## P3.6 Position correction

Objects that end up inside each other are now pushed apart, gently, over a few
ticks. The previous task stopped objects moving *further* into each other, but
couldn't undo overlap that was already there: rubble placed overlapping in the
doorway, or a crate sunk into a wall. Each tick now removes part of any overlap
beyond a tiny 5 mm allowance, which keeps resting objects calm instead of
jittering. Lighter objects are moved more; walls and the pusher never move. The
fix moves positions only, so nothing gets flung away.

**Demo:** a new test scene, `configs/overlap_test.json`: four crates placed up
to 30 cm inside each other, and one crate half inside the right-hand wall.
They separate within a sixth of a second and stay still.

![Clip: crates placed inside each other separate gently](demos/P3.6-overlap.gif)
![Start: crates inside each other and the wall](demos/P3.6-overlap-start.png)
![Half a second later: separated, resting](demos/P3.6-overlap-after.png)

```text
tick   time    deepest overlap   fastest object
   1  0.008 s     300.0 mm       0.000 m/s
   5  0.042 s      54.9 mm       0.000 m/s
  10  0.083 s      10.6 mm       0.000 m/s
  20  0.167 s       5.1 mm       0.000 m/s
 120  1.000 s       5.0 mm       0.000 m/s
```

The doorway's overlapping rubble (P3.1) is now sorted out in the first third of
a second.

**Tests:** 7 new tests (171 in all), all passing. Four planted bugs were each
caught.

## P3.7 Friction

Things now grip. Pushed crates slow down and stop instead of sliding across the
arena as if on ice, a box riding on another box is carried along, and a stack
on a slope stays put. Friction follows the textbook rule: it can resist up to a
fixed share of how hard two things press together, so heavy objects grip
harder, but a heavy and a light crate slide the same distance.

**Demo:** the doorway again. In P3.5 the shoved rubble skidded to the far
walls; now it stops a short way past the pusher.

![Clip: the doorway with friction, rubble stops near the pusher](demos/P3.7-doorway.gif)
![The collision scene with friction](demos/P3.7-collisions.gif)

**Checked against the textbook:** a crate sliding at 2 m/s should stop after
v^2 / (2 x friction x g):

```text
friction   mass     slid      textbook
  0.1        1 kg   2.03 m      2.04 m
  0.1      500 kg   2.03 m      2.04 m
  0.3        1 kg   0.67 m      0.68 m
  0.5        1 kg   0.40 m      0.41 m
  0.5      500 kg   0.40 m      0.41 m
  0.8        1 kg   0.25 m      0.25 m
```

**Tests:** 9 new tests (180 in all), all passing. Four planted bugs; one of
them (friction not carried over between ticks) slipped past the first tests,
so I measured its effect (a stack on a slope creeping 3 cm in 10 s) and added a
test that catches it.

## P3.8 Pusher contacts

The pusher no longer drives through walls. It stops when it reaches one, and
it also stops when something it's pushing gets trapped against a wall (or a
row of things ends at a wall), so nothing is squeezed through anything. Driven
at an angle into a wall, it slides along it instead of stopping dead. Anything
that can move is still shoved at full speed, however heavy.

**Demo:** a new test scene. The pusher shoves a crate, sweeps a heavy drum
sideways, then pins the drum against the far wall and stops there.

![Clip: the pusher pins a drum against the far wall and stops](demos/P3.8-pusher.gif)

The same run in numbers: the pusher's speed drops to zero once the drum
touches the wall.

```text
time    pusher z   pusher speed   drum z (far wall at -1.5)
1.25 s   -0.20        2.0 sideways  -1.00
1.50 s   -0.70        2.0 forward   -1.07
1.75 s   -0.85        0             -1.22   drum against the wall: stopped
2.00 s   -0.85        0             -1.22   still trying to drive forward
```

**Tests:** 8 new tests (188 in all), all passing. Four planted bugs, all
caught: no blocking, no backing out of walls, ignoring rows of crates, and a
full stop instead of sliding along walls.

## P3.9 Sleeping

Objects that have settled now "fall asleep": after half a second of staying
still, the simulation stops working on them until something disturbs them.
A sleeping pile is frozen exactly in place, so it can't slowly creep or
jitter, and it costs almost nothing. Anything moving that touches a sleeper
wakes it (a crate, the pusher), and so does losing what's underneath it.

**Demo:** the doorway scene with the usual drive. The rubble starts settled
and falls asleep within 0.6 s. Each time the pusher reaches it, the objects
it hits wake up, then go back to sleep once they stop. By 3.6 s everything is
asleep, and stays asleep.

![Chart: objects awake over time in the doorway scene](demos/P3.9-sleeping.png)

**Tests:** 12 new tests (200 in all), all passing. Five planted bugs; two
slipped past the first tests (a sleeper keeping its old speed, and the
half-second count not starting again after a shove), so I added a test for
each, and both are now caught.

## P3.10 Support heuristic

Objects in RubbleSim can't rotate, so until now a box hanging with its middle
past the edge of the box below just balanced there. Now such a box slides off
the edge and drops, standing in for tipping over. A box with its middle still
over its support stays put, and a plank across two crates is held up by both.

**Demo:** four arrangements, left to right: a box with its middle 15 cm past
the edge (slides off), one 15 cm inside the edge (stays), a plank across two
crates (stays), and a leaning staircase of three (the top two come down).

![Clip: overhanging boxes slide off; supported ones stay](demos/P3.10-support.gif)

**It's a stand-in, and says so:** a real box would tip and land on its side;
here it slides off and lands upright. And each box is only checked against
what's directly under it, so a tower where each box is just supported stands
even if the tower as a whole leans too far.

**Tests:** 9 new tests (209 in all), all passing. An older test caught a
problem: a box being slid off was pushed into its neighbour faster than
overlaps get cleared. Now it leans on the neighbour instead. Five planted
bugs; one slipped past at first (the floor not counting as support), so I added
a test that catches it.

## P3.11 Spatial hash grid

Finding which objects might be touching is now fast. Until now the simulation
compared every object with every other one, so twice the objects meant four
times the work. Now space is divided into 1 m cubes, and only objects in the
same cube are compared. The answers are exactly the same, just found much
faster, so big scenes later on (thousands of pieces of rubble) are affordable.

**Demo:** the time to find touching pairs, old way vs new:

```text
objects   compare everything   grid        faster
  1,000        2.8 ms           0.13 ms      22x
  4,000       39   ms           0.82 ms      47x
 16,000      427   ms           3.9  ms     110x
```

A simulation step has 8.3 ms, so the old way couldn't keep up past about
2,000 objects.

![Chart: time to find pairs, old way vs grid](demos/P3.11-broadphase-speed.png)

The doorway seen from above: shaded squares are cells with something in them.
The grid compares 112 pairs instead of 435, and the floor is kept out of it.

![The doorway from above with its occupied cells](demos/P3.11-doorway-cells.png)

**Tests:** 14 new tests (223 in all), all passing, and every older test now
runs through the grid too. Seven planted bugs, all caught.

## P3.12 Compare broadphases

Proof that the fast way of finding touching objects (P3.11) gives exactly the
same answer as the slow, obviously correct way. A fast method that missed one
pair in a thousand would let objects pass through each other now and then,
the worst kind of bug: rare and hard to reproduce. Now thousands of scenes are
run through both methods and must match exactly.

**Demo:** the same check over 2,000 random scenes, each with four cell sizes:

```text
scenes checked (seed x cell size): 8000
objects: 396613
overlapping pairs: 1507558
comparisons, brute force: 210088252
comparisons, grid: 54982405 (26.2%)
scenes where the grid differed: 0
```

The tests use three kinds of scene: random ones (any mix of tiny, huge,
turned, fixed and sleeping objects), ones built so that boxes sit exactly on
cell edges (where rounding mistakes hide), and the real doorway with the
pusher driving through it at random.

**Tests:** 4 new tests (227 in all), all passing. I planted four bugs in the grid. Three
were caught, and one of them only by the boxes-on-cell-edges scenes, which is
why those are there. The fourth (letting huge objects into the grid) never
gives a wrong answer, only a slow one: the tests went from under 4 s to over
40 s before I stopped them, and a P3.11 test that counts the grid's work
catches it.

## P3.13 Contact records

Every contact is now written down in a form the rest of the program can use:
when it happened, which two objects, where, which way they push apart, how
fast they were coming together, and how hard they pressed. "How hard" is the
push the physics actually applied, so a big hit shows up as a big number and a
box resting on another shows its weight. The debug view, heatmaps and
measurements in later phases are built on these records.

**Demo:** the collision scene. The strength of the hardest contact at each
moment; the spikes are the hits, the flat line is the stack resting.

![Chart: strength of the hardest contact each step](demos/P3.13-contact-strength.png)

The numbers match the physics: the pusher hitting a 20 kg crate at 2 m/s
should give about 20 x 2 x 1.1 = 44 (recorded 44.8), and the resting stack
should press with its weight each step, 1.63 (recorded 1.63).

```text
tick  time   pair   closing    strength
  38  0.32 s   7-8   3.08 m/s   52.04   15 kg crate lands on 30 kg crate
  32  0.27 s   5-11  2.00 m/s   44.82   pusher hits 20 kg crate
 320  2.67 s   5-11  1.41 m/s   31.84   pusher hits it again, at an angle
  68  0.57 s   7-8   0.00 m/s    1.63   the stack at rest
```

**Tests:** 8 new tests (235 in all), all passing. Four planted bugs; one
slipped past at first (measuring closing speed wrongly only shows when things
slide), so I added a test for it. While making the chart I noticed a sleeping
stack keeps reporting its weight; that's sensible (it still presses), so I made
it deliberate, documented and tested.

## P3.14 Stability tests (end of Phase 3)

Phase 3's goal, "a stack stands still until hit, and the scene comes to rest
without jitter", is now checked automatically on every build:

- a tower of five crates stands perfectly still for 10 seconds, even when the
  crates get heavier towards the top (up to 10 times);
- when the pusher knocks it, it comes down and settles again;
- after the pusher stops, a pushed scene is completely at rest within about a
  second (0.6 to 1.0 s over 10 layouts; the test allows 5);
- in 15 seconds of random driving, nothing ever leaves the arena or sinks into
  the floor, checked at every moment.

**Demo:** the pusher knocks the bottom crate out of a tower.

![Clip: the pusher knocks the bottom crate out of a tower](demos/P3.14-stack.gif)

Notice the tower drops straight down by one crate instead of toppling. Boxes
here can't rotate, so they can't tip over. This is the main limit of the
physics, and the moment to decide about it (see the next section).

**Tests:** 4 new tests (239 in all), all passing. Five planted bugs (no warm
starting, fewer solver passes, no sleeping, no overlap correction, no floor
push-back) were all caught. The tests also found two limits, now measured and
recorded: stacks get soft when a crate sits on one many times lighter, and tall
towers ride along on their bottom crate instead of falling.

## P4.1 MuJoCo trial (Phase 4 starts)

At the graphics checkpoint you described the final product: a robot pushing
everyday objects that each behave their own way. Our own physics can't do that
(its boxes never turn), so we added a new Phase 4: **MuJoCo**, the physics
engine robotics teams use, alongside ours. Before changing any project code I
tried it out in a scratch folder.

**Demo:** drawn from MuJoCo's results, seen from the side. The yellow bar is
the blade; the red line on the ball and pipe turns as they spin.

![Side view: tower topples, ball rolls off, pipe rolls](demos/P4.1-mujoco-trial.gif)

- **A tower knocked at its base really topples.** It falls backwards over the
  blade, as a real one would.
- **A ball sitting on a crate rolls off when the crate is pushed.** Left
  alone, it stays balanced on top, which is also what happens in reality.
- **A pipe pushed side-on rolls away.** Pushed end-on, it slides and stops.
- **A rolled ball behaves like a real one.** It settled at exactly the speed
  the textbook predicts (3/5 of its launch speed), then slowed with rolling
  friction.
- **The same run twice gave identical results**, and 250 objects took a tiny
  fraction of each step.

**What went wrong:** MuJoCo's own code comment lists the friction settings in
the wrong order, so my first rolling-friction test did nothing; printing what
MuJoCo actually used found it. And a settled heap was slow until sleeping was
switched on.

**Plan changes:** the new Phase 4 has 11 tasks (22 hours); the old Phases 4 to
9 are now 5 to 10, and every reference in the study notes was updated. Older
lessons that said "no rotation" now point to the new phase.

## P4.2 MuJoCo joins the build

MuJoCo is now downloaded, built and linked by the project's normal build
command, like the other libraries we use. Nothing uses it yet, so the app
behaves exactly as before; the next tasks plug it in.

**Demo:** the two new checks, as the test program prints them:

```text
TEST CASE:  The pinned MuJoCo version is linked, matching its headers
  CHECK( 4.1.0 == 4.1.0 )
  CHECK( true )                      headers and library agree
TEST CASE:  MuJoCo builds a scene in code and steps it
  CHECK( 4.94588 >  4.9 )            a ball fell 4.95 m in 1 second
  CHECK( 4.94588 <  5 )              (textbook: 4.9 m, plus the usual
  CHECK( -9.81 == Approx( -9.81 ) )   half-step), at 9.81 m/s
```

**Tests:** 2 new, 241 in all, passing, no new warnings. The first build from
scratch now takes about 5 minutes (MuJoCo is about half of that); after that
only changed files rebuild. MuJoCo is compiled optimised even in our debug
build, so tests that use it stay fast.

## P4.3 The physics engine switch

The world no longer does the physics itself: it hands each step to a
**physics engine**, and each scene file can say which one with
`"physics": "box"`. Our own engine was lifted out into its own piece,
unchanged, and MuJoCo will plug into the same socket in P4.6. Everything
else (saving and restoring, replays, the debug views and exports to come)
works the same whichever engine runs.

**Demo:** proof that moving 80 lines of physics changed nothing. Before the
change I recorded every number of 15 scripted runs (five scenes, three
layouts, 900 steps each); after it, the same runs gave the same file, down to
the last bit:

```text
before.bin  d1d2cb3cb5be1a5d3a147c31050c2928f89b4e9f  (244,012 bytes)
after.bin   d1d2cb3cb5be1a5d3a147c31050c2928f89b4e9f
IDENTICAL
```

A scene asking for MuJoCo today gets a clear message instead of a crash:

```text
/physics: the "mujoco" engine isn't available yet (P4.6)
```

**Tests:** 7 new (248 in all), all passing, no warnings, including a
stand-in engine that records exactly what the world asks of it. Five planted
bugs were all caught.

## P4.4 Rotation in the world state

Every object can now say which way it is facing and how fast it is spinning.
Facing is stored as a quaternion (four numbers that describe any turn without
the flaws of three angles), and spin as a speed about an axis. Our box engine
still can't turn things, so it keeps both fixed; MuJoCo will be the first
engine to change them (P4.6, P4.7).

Nothing looks different, and that's the point: the turned crates, the
laid-down pipe and the angled planks are exactly where they were.

![The blocked doorway, with rotations now stored as quaternions](demos/P4.4-doorway-quaternions.png)

A small example: a quarter turn about the vertical axis is the quaternion
(0.707, 0, 0.707, 0), and turning a 2 m plank that way makes it lie along the
other axis. A test checks exactly this from a scenario file.

**Physics unchanged:** of 31,229 numbers recorded from 15 scripted runs, 624
changed, by at most 0.00000024 (the last digit a float can hold), only for
objects that start turned.

**Tests:** 8 new (256 in all), all passing, no warnings. Five planted bugs
were all caught.

## P4.5 Shapes and materials

Scenes can now contain balls and capsules (a cylinder with rounded ends) as
well as boxes and cylinders, and each object can have its own material: how
heavy it is (or how dense, and RubbleSim works out the weight), how grippy,
how much it resists rolling, and how bouncy. Nothing moves differently yet;
that comes when MuJoCo runs the scene (P4.6 and P4.7).

A new test scene has a football, a lead pipe, a gas canister, a radio and two
wooden crates with a ball balanced on top. Until P4.9 adds their proper
shapes, the balls and the canister are drawn as cylinders.

![The shapes test scene (balls and the red canister drawn as cylinders for now)](demos/P4.5-shapes-scene.png)

A file that asks for something impossible gets a clear message:

```text
shapes_test.json: /objects/0/size: a sphere's three sizes (its diameter) must be equal
shapes_test.json: /objects/4: give "mass" or "density", not both
```

A wooden crate 0.5 m on each side at 500 kg per cubic metre comes out at
62.5 kg, worked out from its volume.

**Tests:** 7 new (263 in all), all passing, no warnings; physics unchanged.
Five planted bugs were all caught.

**Try it:** `./build/rubblesim --scenario configs/shapes_test.json`

## P4.6 Build the MuJoCo model

RubbleSim can now describe its world to MuJoCo: the ground, the walls, every
loose object with its true shape, weight and grip, and the pusher as a body
that commands move and nothing can push. MuJoCo uses different axes (up is z,
not y) and different ways of measuring shapes (half-sizes, radii); one piece
of code does all the translating. Nothing steps it yet; that's next.

This is the shapes scene as MuJoCo sees it, drawn from MuJoCo's own data:
round balls, a capsule with rounded ends, the pipe lying on its side.

![The shapes scene as MuJoCo sees it, from above and from the side](demos/P4.6-mujoco-model.png)

A piece of what MuJoCo receives, saved in its own file format:

```xml
<body name="object5" pos="-2 -1 0.11">        <!-- the football -->
  <joint type="free"/>
  <geom size="0.11" condim="6" priority="1" friction="0.8 0.005 0.01" mass="0.43"/>
</body>
<body name="object12" pos="0 -3 0.25" mocap="true">   <!-- the pusher -->
  <geom size="0.7 0.075 0.25" type="box"/>
</body>
```

**Something learned:** MuJoCo's bouncy contacts are unstable at RubbleSim's
120 steps a second: a ball set to be very bouncy came back 50 times faster
than it fell. So in MuJoCo nothing bounces for now; the box engine still uses
bounciness.

**Tests:** 10 new (273 in all), all passing, no warnings. Seven planted bugs
were all caught.

## P4.7 Step and sync

MuJoCo now runs the world. Put `"physics": "mujoco"` in a scenario and things
behave by shape for the first time: balls and pipes roll, a pushed stack
topples, a crate lands on its side, a ball rolls off the crate it sat on.

![The shapes scene on MuJoCo after the pusher's sweep: the top crate on its side, the ball rolled off, the canister knocked over](demos/P4.7-after-push.png)

Animation: [P4.7-mujoco-shapes.gif](demos/P4.7-mujoco-shapes.gif) (balls and
the canister still look like cylinders until P4.9).

**Two changes, found by testing:**

- The pusher is now a heavy body driven by motors with a strength limit,
  like a real robot. The first plan (a body MuJoCo moves without collisions)
  let it drive straight through walls.
- MuJoCo takes 4 small steps for every one of ours. With one, objects
  squeezed against a wall were sometimes thrown over it (18 of 90 random
  test drives); with four, none.

**Checks against textbook results:** a ball falls exactly as gravity says; a
ball thrown sliding settles into rolling at 5/7 of its speed.

**Tests:** 14 new (287 in all), all passing, no warnings; our own engine's
results unchanged. Seven planted bugs were all caught.

**Try it:** `./build/rubblesim --scenario configs/shapes_test.json`

## P4.8 Contacts and sleeping

MuJoCo now says where things touch and how hard, and which objects have come
to rest, in the same form as our own engine. That's what the debug views and
the "how long until everything settles" number will read.

![Objects still moving over time for the same push through the doorway: our engine settles at 3.8 s, MuJoCo at 4.9 s](demos/P4.8-settling.png)

MuJoCo stirs things up more (things tip and roll now) and settles about a
second later on this run. Some runs take longer: a pipe knocked rolling can
roll for up to 21 seconds.

A few of the contact records while the robot pushes the crates
([full table](demos/P4.8-contacts.txt)): the robot pressing the bottom
crate's corner at an angle, the ball sitting on the top crate, and the top
crate slid back onto the robot.

**Tests:** 10 new (297 in all), all passing, no warnings. Six of seven
planted bugs caught; the seventh changes nothing measurable.

## P4.9 Draw what rotates

Balls now look like balls and capsules like capsules, instead of the
cylinders they were drawn as since P4.5.

![A red ball and a green capsule seen from the front](demos/P4.9-round-shapes.png)

![The shapes scene after the push: round balls, a rounded capsule](demos/P4.9-after-push.png)

Animation: [P4.9-rolling-shapes.gif](demos/P4.9-rolling-shapes.gif).

A capsule can't simply be stretched: its round ends would become ovals. So
it is drawn as a tube with a ball at each end. A new picture test draws the
ball and capsule offscreen and checks a few pixels that would be wrong if
either were drawn as a cylinder or a stretched ball.

**Tests:** 7 new unit tests (304 in all) and the new picture test, all
passing, no warnings. All 5 planted bugs caught.

**Try it:** `./build/rubblesim --scenario configs/shapes_test.json`

## P4.10 Shape behaviour tests

Automatic checks that each shape behaves like the real thing, with answers
worked out in advance from physics formulas:

![Left: a rolling ball slows down in a straight line, close to the formula. Right: a pipe pushed across its length rolls on for metres; pushed along it slides and stops after 0.4 m](demos/P4.10-shape-behaviour.png)

- a rolling ball slows at the rate the formula says (within 4%) and stops;
- a ball balanced on a crate stays there until the crate is pushed, then
  rolls off;
- a pipe rolls when pushed across and slides to a stop when pushed along;
- five crates stack and stay stacked; a dropped crate lands level on top;
- the same run twice is identical to the last bit at every tick.

**Tests:** 6 new (310 in all), all passing. Five planted physics bugs (no
rolling friction, wrong shapes, and so on) were all caught.

## P4.11 Compare the engines

The same crate tower, pushed the same way, in our own engine and in MuJoCo:

![Our engine: crates dropped straight down and still stand two and three high](demos/P4.11-stack-box.png)

![MuJoCo: every crate tumbled to the floor](demos/P4.11-stack-mujoco.png)

| | Our engine | MuJoCo |
| --- | --- | --- |
| Pile height at the end | 2.4 m | 0.6 m (one crate) |
| Furthest a crate went | 1.4 m | 3.3 m |
| Settled after the hit | 1.5 s | 2.2 s |
| Time per step | 2 µs | 11 µs |

Our engine can't tip things over, so a knocked tower just drops; MuJoCo's
tumbles. MuJoCo is 5 to 40 times slower per step but still uses well under
2% of the time available. In the messier doorway scene it usually settles
within 3.3 s, but a rolling pipe or a drum wobbling on its rim like a
spinning coin can keep things moving much longer.

**Tests:** 2 new (312 in all), all passing. Phase 4 is complete.

## P5.1 Debug draw

Phase 5 is about seeing *why* things happen. The first piece is a way to draw
coloured lines over the scene, which later tasks use for boxes, contact
arrows and trails. To show it working: the world's axes at the centre, red
for x, green for y (up) and blue for z, partly hidden by the crate in
front.

![The demo scene with red, green and blue axes at the centre](demos/P5.1-axes.png)

All the lines of a frame are sent to the graphics card at once and drawn
with one call, so thousands cost about the same as a few.

**Tests:** 3 new (315 in all) and a new pixel check in the picture test,
all passing. Four planted bugs, all caught (one only after tightening the
pixel check).

## P5.2 Bounds and sleep state

Every object now has a wireframe box around it, coloured by its state:
**green** moving, **blue** at rest, **magenta** the robot, **light grey** the
walls and floor. You can watch a pile settle as the boxes turn from green to
blue.

![The shapes scene during the push: the knocked stack green, the far objects blue, the robot magenta](demos/P5.2-shapes-bounds.png)

Animation: [P5.2-settling.gif](demos/P5.2-settling.gif).

Two fixes the first pictures showed: lines lying exactly on a surface broke
up (they now sit a hair in front), and a rolling ball's box grew and shrank
as it turned (MuJoCo objects now get boxes that fit their real shape).

**Tests:** 9 new (324 in all) and two new pixel checks, all passing. Six
planted bugs, all caught (two only after adding tests for them).

## P5.3 Contacts and normals

You can now see where things touch. Each contact is a small **white cross**,
with an **orange arrow** showing which way the push goes; the harder the
push, the longer the arrow. They are drawn through the objects, because a
contact between two stacked crates is hidden inside them.

![The stack test as the robot hits it: an arrow up into each crate from the one below, and a sideways one from the robot](demos/P5.3-stack-contacts.png)

![The shapes scene during the push](demos/P5.3-shapes-contacts.png)

Animation: [P5.3-contacts.gif](demos/P5.3-contacts.gif).

**Tests:** 5 new (329 in all) and a new picture check that looks at two
stacked crates from the front, all passing. Five planted bugs, all caught.

## P5.4 Velocity arrows

Everything that moves now has a **cyan arrow** from its centre, pointing the
way it is going. The arrow shows where it will be half a second later, so a
fast object has a long arrow. Objects at rest have none, so you can watch the
arrows disappear as a pile settles.

![The robot shoving the tower sideways: each moving crate has a cyan arrow](demos/P5.4-stack-velocity.png)

Animation: [P5.4-velocity.gif](demos/P5.4-velocity.gif).

**Tests:** 2 new (331 in all) and a new picture check of a falling crate,
whose speed is worked out by hand, all passing. Seven planted bugs, all caught.

## P5.5 Grid cells

You can now see the grid the simulation uses to find what might be touching.
Space is cut into 1 m cubes, and only objects in the same cube are compared.
Each cube that holds something is drawn as a wireframe: **dim** if one object
is in it, **yellow** if two or more are (that's where the comparing happens).
On the MuJoCo engine nothing is drawn: it has its own way of finding pairs.

![The tower in a column of yellow cells; the walls in a ring of dim ones](demos/P5.5-stack-grid.png)

![The blocked doorway from above](demos/P5.5-doorway-grid.png)

Animation: [P5.5-grid.gif](demos/P5.5-grid.gif).

**Tests:** 5 new (336 in all) and a new picture check, all passing. Eight
planted bugs, all caught.

The view is busy with everything on at once; P5.9 adds switches for each
overlay.

## P5.6 Collision pairs and graph

You can now see **who is touching whom**. A thin lavender line links the two
objects of each contact, through the point where they touch. The control
panel lists every contact in a table (which two objects, which way, how deep,
how hard) and counts the **touching groups**: separate piles of objects
joined by contacts, and how big the biggest is.

![The stack with the contact list: 5 contacts, 1 group of 5 crates](demos/P5.6-stack-graph.png)

![The blocked doorway: 12 contacts in 3 groups](demos/P5.6-doorway-graph.png)

Animation: [P5.6-graph.gif](demos/P5.6-graph.gif).

**Tests:** 6 new (342 in all) and the contacts picture check extended to the
links and the panel's table, all passing. Eight planted bugs; one crashed the
tests instead of failing them, so the code was rewritten so that mistake
can't happen at all.

## P5.7 Object IDs

Every object now shows its **number** just above it, in the same colour as
its box (green moving, blue resting, magenta the robot, grey walls). Now the
contact list's "8-12" can be found in the picture.

![The stack with every object's number](demos/P5.7-stack-ids.png)

![The blocked doorway with numbers](demos/P5.7-doorway-ids.png)

Animation (with the panel): [P5.7-ids.gif](demos/P5.7-ids.gif).

**Tests:** 3 new (345 in all) and the contacts picture check now also looks
for the label, all passing. Six planted bugs, all caught.

## P5.8 Trajectory trails

Moving objects now leave a **trail**: a thin warm line through where they
have been in the last two seconds, bright near the object and fading
behind it. When something comes to rest, its trail fades away.

![The robot's route through the shapes scene](demos/P5.8-shapes-trails.png)

![The tower coming down](demos/P5.8-stack-trails.png)

Animation: [P5.8-trails.gif](demos/P5.8-trails.gif).

**Tests:** 4 new (349 in all) and a new picture check of a falling crate's
trail, all passing. Seven planted bugs, all caught.

## P5.9 Overlay toggles

Each debug layer can now be switched **on and off**: number keys **1 to 8**,
a checkbox each in the panel's new "Overlays" section, or `--show` /
`--hide` when starting the app. The grid cubes now start **off**, since they
filled the picture.

| Key | Layer | Key | Layer |
| --- | --- | --- | --- |
| 1 | Boxes and state | 5 | Trails |
| 2 | Contacts | 6 | Grid cells (off at start) |
| 3 | Contact links | 7 | Object numbers |
| 4 | Velocity arrows | 8 | Axes |

![The doorway with the usual layers](demos/P5.9-doorway-default.png)

![The same moment with only contacts, links and numbers](demos/P5.9-doorway-contacts-only.png)

**Tests:** 4 new (353 in all) and three picture checks extended to the
switches, all passing. Five planted bugs, all caught. The number keys need a
real keyboard, so try them live: `./build/rubblesim`, then press 1 to 8.

## P5.10 Timing panel

The panel now has a **Timing** section that shows what the simulation
costs: a graph of how long each recent frame took, then a small table of
milliseconds per frame (average and worst over the last 4 seconds) for the
whole frame, the physics, its two main parts (finding which objects might
touch, and working out the contacts) and the drawing. Under it: how many
possible pairs were checked, and how many actually touch.

![The timing section in the blocked doorway after 2 seconds of pushing](demos/P5.10-timing-doorway.png)

The same numbers come out of a run without a window:

```text
$ ./build/rubblesim --headless --ticks 600 --scenario configs/blocked_doorway.json
ticks      600 (5.00 s simulated)
wall time  115.36 ms (5201 ticks per second)
stepping   115.11 ms (broadphase 31.99 ms, contacts 66.85 ms)
```

About a fifth of a millisecond per step for 30 objects (in the unoptimised
debug build), more than half of it on contacts.

**Tests:** 9 new (362 in all) and a new picture check of the timing
section, all passing. Nine planted bugs, all caught. In the live app the
frame line sits near 16.7 ms: the screen refreshes 60 times a second and
the app waits for it, while the actual work is well under 1 ms. Try it:
`./build/rubblesim --scenario configs/blocked_doorway.json`.

**Phase 5 is complete:** every contact can be inspected on screen while
paused and single-stepping.

## P6.1 State hash

Phase 6 is about **replay**: record a run and play it back exactly. The
first tool for that is a **fingerprint** of the whole world: one 16-digit
number worked out from every object's position, speed, spin and sleep
state, plus the contacts. Two worlds in exactly the same state give the
same number; the tiniest difference (the last digit of one crate's speed)
gives a completely different one. Comparing two runs then means comparing
one number per tick.

The panel shows it live (the "Hash" line), and runs without a window print
it at the end:

```text
$ ./build/rubblesim --headless --ticks 600 --scenario configs/blocked_doorway.json
state hash 95fa7566d87e2c18      <- run it again: the same
  with --seed 7:   95b5475b1b49881e
  with --ticks 601: dabca9bacda3a0f7
```

![The hash in the panel, under the object count](demos/P6.1-hash-panel.png)

**Tests:** 11 new (373 in all), all passing. The expected value in one test
was checked with a separate Python version of the same calculation
([P6.1-hash-reference.py](demos/P6.1-hash-reference.py)). Eight planted bugs,
all caught. The panel got one line shorter elsewhere to make room.

## P6.2 Determinism test

RubbleSim can now **check itself for repeatability**: it builds the same
scenario twice, runs both side by side with exactly the same driving, and
compares their fingerprints after every step. If they ever differ, it says
on which step, which object, and what differed, with both values.

```text
$ ./build/rubblesim --scenario configs/blocked_doorway.json --check-determinism --ticks 600
compared   601 states (start + 600 ticks)
result     identical; final hash 95fa7566d87e2c18
```

A new automatic check runs this for **all 8 example scenarios** (including
the MuJoCo one), and also runs each one in two separate programs and
compares the results. All identical.

To prove it catches real problems, I planted a hidden shared counter that
nudged the robot every 997th step. The check reported exactly:

```text
result     DIVERGED at tick 499
first      object 29 velocity: (-1.41411352, 0, 1.41421354) vs (-1.41421354, 0, 1.41421354)
```

**Tests:** 7 new (380 in all) and the new scenario check, all passing. Five
planted bugs, all caught.

## P6.3 Recorder

You can now **record a run**: start RubbleSim with `--record FILE` and when
you close it, the file holds everything needed to play the run again: the
scenario, the seed, the settings, where every object started, and what the
robot was told to do on every step. Because the simulation is repeatable,
that's all a replay needs; no video, no positions per frame.

```text
$ ./build/rubblesim --scenario configs/blocked_doorway.json --headless --ticks 600 --record run.json
Recorded 600 ticks to run.json
```

Five seconds of driving is a 6.6 KB file
([example](demos/P6.3-doorway-recording.json)); the driving itself is four
lines, because a held key is stored once with how long it was held:

```text
 "commands": [
   [0.0,-1.0,60],
   [1.0,0.0,90],
   [0.0,-1.0,90],
   [-1.0,1.0,360]
 ]
```

**Try it live:** `./build/rubblesim --scenario configs/blocked_doorway.json --record my_run.json`,
drive with W A S D, close the window. (Playing it back is the next task.)

**Tests:** 8 new (388 in all) and a new check that records runs and reads
the files, all passing. Five of six planted bugs caught; the sixth (moments
when the robot stands still not being recorded) can only happen with a real
keyboard, and the next task's replay will catch it.

## P6.4 Player

Recorded runs can now be **played back**: `--replay FILE` rebuilds the
scene from the file and drives the robot exactly as it was driven. The
playback is not an approximation: it ends in exactly the same state as the
original run (same fingerprint), and recording a replay gives back the same
file, byte for byte. If the scene no longer builds the way it did when
recorded, it warns and names the first object that moved.

![The replay at tick 300 of 600, with the panel](demos/P6.4-replay-panel.png)

Animation: [P6.4-replay.gif](demos/P6.4-replay.gif).

**Try it live:**

```text
./build/rubblesim --replay docs/study/demos/P6.4-doorway-run.json
```

Or record your own drive and replay it:

```text
./build/rubblesim --scenario configs/blocked_doorway.json --record my_run.json
./build/rubblesim --replay my_run.json
```

While it plays you can orbit the camera, pause (Space), step (N) and switch
overlays (1 to 8); it stops on the last recorded step.

**Tests:** 8 new (396 in all) and a new playback check over four scenes
(including MuJoCo), all passing. Five planted bugs, all caught. This also
closes the gap from P6.3: moments when the robot stands still are now
tested.

## P6.5 Replay verification

Every replay now **checks itself as it plays**. Recordings store the
world's fingerprint every half second (and at the end), and playback
compares its own fingerprint at the same moments. The panel shows
"matches" while it does and "DIFFERS from tick N" the moment it doesn't;
a replay without a window prints the verdict and fails if they differ.

To show it, I played the same run twice: the real recording, and a copy
where the checkpoint at tick 300 was changed, as if the run had gone
differently there.

![The panel during a faithful replay: matches](demos/P6.5-matches.png)

![The changed copy after tick 300: DIFFERS from tick 300](demos/P6.5-differs.png)

Animation: [P6.5-verify.gif](demos/P6.5-verify.gif).

```text
$ ./build/rubblesim --replay docs/study/demos/P6.4-doorway-run.json --headless
verified   10 of 10 checkpoints match
$ ./build/rubblesim --replay docs/study/demos/P6.5-tampered-run.json --headless
warning: the replay no longer matches the recording at tick 300 (recorded 0123456789abcdef, now 3f3f5e6ba5026deb)
verified   NO: differs from the recording at tick 300
```

**Try it live:** `./build/rubblesim --replay docs/study/demos/P6.5-tampered-run.json`
and watch the panel's first line when the run passes 2.5 seconds.

**Tests:** 4 new (400 in all) and the recording and playback checks
extended, all passing. Six planted bugs, all caught (one only after I
fixed a test whose run length happened to hide it).

## P6.6 Keyframes

During a replay, RubbleSim now keeps a **full snapshot of the world every
second** (every 120 steps), in memory. They're what will make jumping
around a recording fast in the next task: to reach any moment, it restores
the snapshot just before it and simulates at most 119 steps, instead of
replaying everything from the start.

![Steps to simulate to reach each moment: with and without keyframes](demos/P6.6-keyframes.png)

The panel's first line now counts them as the replay plays ("…, 3
keyframes)").

Animation: [P6.6-keyframes.gif](demos/P6.6-keyframes.gif).

One finding along the way: a snapshot must include the physics engine's
own memory. For MuJoCo, saving only our objects and carrying on from them
gives a slightly different run; copying the whole world (engine included)
is exact. Tested on both engines. It costs about 6 KB per snapshot on our
engine and about 340 KB on MuJoCo.

**Try it live:** `./build/rubblesim --replay docs/study/demos/P6.4-doorway-run.json`
and watch the keyframe count on the panel's first line.

**Tests:** 5 new (405 in all), all passing. Five planted bugs: four
caught; the fifth changed nothing about what the program does, so there
was nothing to catch (the lesson explains).

## P6.7 Timeline scrubbing

A replay can now **jump to any moment**, forwards or backwards, and land on
exactly the state that playing straight through would reach. It restores
the snapshot from just before that moment (P6.6) and simulates the rest;
small steps forward just carry on from where it is.

Measured on the doorway run: jumping back from the end costs at most about
11 ms, instead of up to 70 ms (and growing with the length of the
recording) when replaying from the start.

![Time to jump back from tick 600: with keyframes vs from the start](demos/P6.7-seek-timing.png)

What scrubbing looks like: the doorway run forwards to the end, back to
tick 160, then forwards again (the panel's tick counts up, down, up):

Animation: [P6.7-scrub.gif](demos/P6.7-scrub.gif).

The window's controls for this (a timeline slider, and keys) are the next
task; this one built and tested the jumping itself.

**Tests:** 7 new (412 in all), all passing, on both physics engines. Six
planted bugs, all caught.

## P6.8 Replay controls

Replays now have **controls**. The panel's new "Replay" section has a
**timeline slider** you can drag to any moment, buttons to jump to the
start or end, a second back or forwards, or a single step, and the
verification status. The keys work too: Left/Right step one tick (hold to
keep going), with Shift a second, Home/End to the ends. Pause, step,
cameras and overlays work during playback as before.

![The replay controls at tick 400](demos/P6.8-replay-controls.png)

Animation: [P6.8-replay-controls.gif](demos/P6.8-replay-controls.gif)
(forwards to the end, back to tick 160, forwards again; the slider
follows).

**Try it live:** `./build/rubblesim --replay docs/study/demos/P6.4-doorway-run.json`,
then drag the slider, or pause with Space and use the arrow keys.

**Tests:** 2 new (414 in all) and the playback check extended (jumping
lands exactly where playing straight would; the slider's handle is in the
right place in a screenshot), all passing. Five planted bugs, all caught.
Dragging and the keys themselves need a real window: they're the one part
to try by hand.

## P6.9 Scrub test

The last check of Phase 6: **jumping around a replay always lands on
exactly the right moment**. A test makes hundreds of random jumps,
forwards and backwards, on both physics engines and with different
snapshot spacings, and compares every landing with the same moment reached
by playing straight through. Every one matches, bit for bit.

Through the app itself, 30 random jumps on the doorway run: all 30 land
exactly (green), and no jump had to simulate more than 114 steps.

![30 random jumps: all exact; steps simulated per jump](demos/P6.9-scrub-test.png)

**Phase 6 is complete.** A recorded run replays with matching fingerprints
at every checkpoint, including after scrubbing backwards and forwards
mid-replay (tested). The pitch and the study guide's "Architecture after
Phase 6" are updated.

**Tests:** 5 new (419 in all), all passing. Four planted bugs: three
caught; the fourth only made jumps slower, not wrong (an earlier task's
test catches that).

## P7.1 Occupancy grid

Phase 7 starts: three repeatable demonstrations with numbers attached. The
numbers need a **map of the floor**, so RubbleSim now keeps one: the arena
cut into 10 cm squares, each marked free, occupied (rubble or a wall), the
robot, or **cleared** (rubble stood there at the start and doesn't any
more). It's the kind of map a real robot plans its route on, and it's how
the doorway scenario will report how much of the passage was cleared.

The doorway at the start and after 5 seconds of pushing:

![The doorway's floor map: start and after 5 s](demos/P7.1-occupancy.png)

```text
$ ./build/rubblesim --scenario configs/blocked_doorway.json --headless --ticks 600
occupancy  free 87.4%, occupied 8.4%, robot 1.2%, cleared 3.0% (100 x 100 cells of 0.10 m)
```

One known simplification: each object covers its box as seen from above,
so the robot's blade, once turned, covers a square rather than a thin strip
(the magenta square in the picture).

**Tests:** 10 new (428 in all), all passing. Six planted bugs, all caught
(one only after I made a test sharper: its example sat exactly where the
right and wrong rules agree).

**Graphics checkpoint:** the next task (P7.2, now P7.10 after the look block was added) adds a **top-down view** of
this map in the window: the first new kind of picture since Phase 5. My
default is a small panel inset in the same flat colours as above, with a
"cleared path" overlay and before/after. If you'd rather it look different
(a larger side view, a heat map, matching the 3D scene's style), now is the
moment to say.

## P7.2 Textures

The first step of the new look: RubbleSim can now put **pictures on its
shapes**. Every box, cylinder and ball has a fixed layout saying which part
of a picture goes where (a box's six faces in a 3 × 2 grid, a drum's side
and lids, a ball wrapped like a world map), so the art in the next step can
be drawn to fit. Pixels stay crisp squares, the pixel-art look. A missing
picture doesn't stop anything: the object is drawn plain and a warning says
which file.

With a built-in test pattern:

![A crate and a ball with the test pattern; the drum's picture file is missing](demos/P7.2-textures.png)

Animation: [P7.2-textures.gif](demos/P7.2-textures.gif).

**Tests:** 10 new (438 in all) and a new picture check, all passing. Eight
planted bugs, all caught; three of them (blurry pixels, a picture never
attached, coordinates not sent) only show on screen, which is what the
picture check is for.

**About the art:** you didn't say whether you own the sprites, so I'm
following my suggestion: the indoor tileset is free to use with credit, and
I'll redraw everything else myself in the same style (some sheets carry
stock-photo watermarks). If you do own any of them, tell me and I'll use
them directly.

## P7.3 Asset pack

The art is here: pictures for all **14 objects**, the **robot's parts**
(head with its cyan visor, body with the amber chest grille, arms and legs,
the blade with hazard stripes) and the **room** (plank floor, wall boards,
and the tileset's bookshelf, cabinet, drawers, rug, window, door, painting
and clock).

![All the new textures, each laid out for its shape](demos/P7.3-textures.png)

On their shapes (sizes roughly real; the next task sets them properly):

![The objects, robot parts and furniture with their textures](demos/P7.3-gallery.png)

Animation: [P7.3-gallery.gif](demos/P7.3-gallery.gif).

Everything except the tileset is drawn by a script in the style of your
sprites (no pixels copied from them), so it can be redrawn or changed in
seconds and always comes out the same. The tileset's author and licence are
credited in `assets/CREDITS.md`. The toy block is one picture in grey that
takes any colour (the blue one above; the red one hides behind the barrel).

**Tests:** a new check of the art (right proportions for each shape, no
holes, credits present, the script makes exactly the committed files, the
gallery draws with no warnings), all 14 automatic checks passing. Five
planted mistakes, all caught.

## P7.4 Object catalogue

Each of the 14 objects now has its **real physics**: size, weight, grip,
how far it rolls and how it bounces, all in one file
(`configs/objects.json`) with notes on where the numbers come from. A
soccer ball is 22 cm and 430 g; the ice cube is 25 kg (ice's density) and
nearly frictionless; the beach ball is big and weighs 100 g. Scenarios now
just name what they want: `{ "kind": "barrel", "position": [x, z] }`.

A new scenario has one of everything for the robot to push into:

![One of every kind, on MuJoCo](demos/P7.4-everyday.png)

Animation: [P7.4-everyday.gif](demos/P7.4-everyday.gif).

**Try it live:** `./build/rubblesim --scenario configs/everyday_objects.json`
and drive into them with W A S D.

The numbers are tested against physics: given the same push, the ice slides
0.32 m and the crate 9 cm, exactly what the friction formula predicts; every
kind dropped onto the floor settles calmly.

**Tests:** 8 new (446 in all), all 14 automatic checks passing. Six planted
mistakes, all caught (two of them typos in the data file itself).

## P7.5 Random object sets

What you asked for: **every run now shows a different mix of objects**.
The new random room picks 8 to 14 of the everyday objects (no more than two
of any kind), in random colours, facing random ways, scattered in front of
the robot, never overlapping. When it starts it prints the run's number:

```text
Seed 752415 (fresh: repeat this run with --seed 752415)
```

So a room you like (or one where something odd happens) can be brought
back exactly, and recordings keep it too: a recorded random room replays
perfectly, even if the object list changes later.

![Four runs, four different rooms](demos/P7.5-rooms.png)

Animation: [P7.5-rooms.gif](demos/P7.5-rooms.gif) (eight seeds, eight rooms).

**Try it live:** `./build/rubblesim --scenario configs/random_room.json`
(run it a few times), or `--seed 303` for the bottom-left room above.

**Tests:** 9 new (455 in all), all 14 automatic checks passing, including:
the same seed always makes the same room, 20 seeds make 20 different
rooms, nothing overlaps, and a recorded random room replays to the exact
same state. Six planted bugs, all caught (one only after I noticed a check
I'd written hadn't actually been saved into the test file).

## P7.6 Room

The grey box is now **a cabin room** built from your interior-design
sprite: a plank floor and boarded walls (the planks stay a metre long on
any size of floor), a window, a door, a painting and a clock on the walls,
the patterned rug, and a bookshelf, cabinet and drawers standing against
the walls. The near wall is cut down so you can see in. The furniture is
solid (the robot and objects bump into it, and random objects never land on
it); the pictures and rug are only drawn.

![The random room in the cabin (seed 303)](demos/P7.6-room.png)

![The empty room, seen level with the floor](demos/P7.6-room-empty.png)

Animation: [P7.6-room.gif](demos/P7.6-room.gif) (the robot driving
through it).

**Try it live:** `./build/rubblesim --scenario configs/random_room.json`.

**Tests:** 7 new (462 in all) and a new picture check of the room, all 15
automatic checks passing. Seven planted bugs, all caught.

The robot is still a yellow box: its model is the next task.

## P7.7 Robot model

The yellow box now has **your robot** behind it: the dark blocky body, the
cyan visor, the amber chest grille and ear lights, the antenna with its
amber tip, and arms reaching forward with claw hands gripping the top of
the blade (which is now steel with hazard stripes). It turns and moves with
the blade. It's drawn only, so the physics and replays are unchanged.

![The robot from the front, the side and behind](demos/P7.7-robot.png)

Animation: [P7.7-robot.gif](demos/P7.7-robot.gif) (it glides for now;
walking and leaning into a push come next).

**Try it live:** `./build/rubblesim --scenario configs/random_room.json`
and drive with W A S D.

**Tests:** 5 new (467 in all) and a new picture check of the robot, all 16
automatic checks passing. Six planted bugs, all caught.

## P7.8 Robot animation

The robot now **walks**: its legs step in time with how fast it moves (one
step every 35 cm, a longer stride the faster it goes), it **leans into a
push** when the blade is shoving something, and **leans back when
reversing**. Movements ease in and out instead of snapping, and look the
same however fast the computer draws.

![Walking, and mid-stride while turning](demos/P7.8-walking.png)

Animation: [P7.8-walking.gif](demos/P7.8-walking.gif).

**Try it live:** `./build/rubblesim --scenario configs/random_room.json`,
drive into a crate and watch it lean in; back away and it leans back.

**Tests:** 6 new (473 in all), all 16 automatic checks passing. Six planted
bugs, all caught.

## P7.9 Pixel look

The whole picture now matches the sprites' retro style: the scene is drawn
small (240 rows) and scaled up so every pixel becomes a crisp square block.
Shapes, textures and edges all share the same chunky pixels. The control
panel stays sharp. The random room uses it by default; press **P** to switch
it off and on.

![Full resolution (left) and the pixel look (right)](demos/P7.9-pixel-look.png)

![Close up](demos/P7.9-pixel-closeup.png)

Animation: [P7.9-pixel.gif](demos/P7.9-pixel.gif).

**Try it live:** `./build/rubblesim --scenario configs/random_room.json`,
press P to compare. `--pixel 144` for even chunkier pixels.

**Tests:** 4 new unit tests and a new picture check, all 17 automatic checks
passing. Six planted bugs: five caught; the sixth turned out to be harmless.

## P7.10 Occupancy view

You can now **see** the floor map. The panel has a "Floor map" section with
two small maps side by side: **Start** (how the floor looked at the
beginning) and **Now**. Orange is something standing there, blue the robot,
and **green the floor the robot has cleared**. Press **9** to draw the same
map on the floor itself, so the cleared path shows up green in the room.

![Start and Now maps in the panel, and the map on the floor](demos/P7.10-floor-map.png)

Animation: [P7.10-floor-map.gif](demos/P7.10-floor-map.gif): the cleared
patches grow as the robot pushes.

**Try it live:** `./build/rubblesim --scenario configs/random_room.json`,
press 9, push some objects.

**Tests:** 4 new unit tests and a new picture check; all 18 automatic checks
pass. Six planted bugs, all caught.

## P7.11 Blocked doorway

The first scenario is finished. Rubble blocks a doorway, and the robot now
**drives itself** to clear a passage: straight in (the pile jams), back
off, push in at an angle from each side, then straight through. The
program **reports how clear the passage is**: before it was 52.8% free,
after **100% free**, with all 251 blocked cells cleared. The passage is
outlined in white on the floor (press 9), and the panel shows the same
numbers.

![Before and after](demos/P7.11-doorway.png)

![The panel's report](demos/P7.11-doorway-panel.png)

Animation: [P7.11-doorway.gif](demos/P7.11-doorway.gif).

**Try it:** `./build/rubblesim --scenario configs/blocked_doorway.json
--headless --ticks 900` prints the report. In the window, you drive it
yourself with the arrow keys and press 9 to see the map.

**Tests:** 4 new unit tests and a new check of the printed report; all 19
automatic checks pass. Six planted bugs, all caught. One of them showed the
drive is fragile: moving one step by a hundredth of a second can leave a
pipe wedged in the doorway.

## P7.12 Stack collapse

The second scenario: a line of eight dominoes leads to two towers of
crates. The robot gives the first domino one gentle push and stops; the
dominoes fall one after another and the last one brings both towers down.
The program **times the chain reaction**: something first moved at 1.63 s,
and everything was still again 4.78 s later, with all 18 objects moved.

![Before, the push, the fall, settled](demos/P7.12-stack-collapse.png)

![The panel's settling line](demos/P7.12-stack-collapse-panel.png)

Animation: [P7.12-stack-collapse.gif](demos/P7.12-stack-collapse.gif).

**Try it:** `./build/rubblesim --scenario configs/stack_collapse.json
--headless --ticks 1200` prints the settling line. In the window, push the
first domino yourself.

**Tests:** 3 new unit tests and a check of the printed line; all 20
automatic checks pass. Six planted bugs: five caught, one (in replay
seeking) not covered yet.

## P7.13 Narrow path

The third scenario: a narrow corridor full of crates and rubble. The robot
drives straight down it. The program now follows **how clear the corridor
is over time**, and the curve tells the story: for the first 4 seconds the
rubble is just bulldozed along (it leaves its spot but stays in the
corridor), then some pieces squeeze aside, and from 5.75 s the pile
**jams** between the walls: nothing changes even though the robot keeps
pushing until 8 s. The panel plots both curves.

![Start, 3 s, 6 s, 10 s](demos/P7.13-narrow-path.png)

![The panel's curves](demos/P7.13-narrow-path-panel.png)

Animation: [P7.13-narrow-path.gif](demos/P7.13-narrow-path.gif).

**Try it:** `./build/rubblesim --scenario configs/narrow_path.json
--headless --ticks 1200` prints the timeline.

**Tests:** 4 new unit tests and a check of the printed timeline; all 21
automatic checks pass. Five planted bugs: four caught (one only after I
made a test more realistic), one turned out to be harmless.

## P7.14 Scripted runs

Each of the three scenarios is now a complete **scripted demo**: it knows
how long it lasts, and it plays the same way and prints **the same
numbers** every time, whether it runs without a window or in one. In the
window the robot follows the script by itself; press an arrow key and you
take over (the panel's "Driver" line says who's driving). At the end the
window prints the results and pauses; R plays it again.

![The three scripted runs](demos/P7.14-scripted-runs.png)

![Who's driving](demos/P7.14-driver.png)

Animation: [P7.14-scripted-runs.gif](demos/P7.14-scripted-runs.gif).

**Try it:** `./build/rubblesim --scenario configs/stack_collapse.json`
(watch it play, or grab the controls), or `--headless` for just the
numbers.

**Tests:** 3 new unit tests and a check that runs each scenario three times
(twice without a window, once drawn) and compares every printed number; all
22 automatic checks pass. Four planted bugs, all caught.

## P7.15 Scenario metrics

Every scenario run now ends with the full set of measurements the plan
asked for: how many objects, how many are touching (now and at the
busiest moment), how far things were moved, how tightly packed the pile
is, how long it took to settle, and how much of the path was cleared.
They're printed the same way with or without the window, and listed in the
panel's Metrics section. Jumping around in a replay now restarts them (the
gap from P7.12, now tested).

![The stack collapse's metrics](demos/P7.15-metrics.png)

![The three scenarios compared](demos/P7.15-compare.png)

Animation: [P7.15-metrics.gif](demos/P7.15-metrics.gif): the numbers
changing as the dominoes fall.

**Try it:** `./build/rubblesim --scenario configs/narrow_path.json
--headless`.

**Tests:** 3 new unit tests and a new replay check; all 23 automatic checks
pass. Six planted bugs, all caught.

## P7.16 Pipe and plank jam

The fourth (optional) scenario, a stress test: a criss-cross heap of
planks and pipes, four layers high, is pushed towards a gap narrower than
most of the pieces are long. Pieces arriving crosswise wedge across the gap
and the heap **jams** after 3 seconds: only half the floor in front clears.
The same heap through a wide gap clears almost completely, proving the gap
causes the jam. It's the most crowded scene so far: up to 34 pairs of
objects touching at once.

![The jam, and the same heap through a wide gap](demos/P7.16-jam.png)

Animation: [P7.16-jam.gif](demos/P7.16-jam.gif) (narrow gap left, wide
gap right).

**Try it:** `./build/rubblesim --scenario configs/pipe_plank_jam.json`.

**Tests:** a new scenario test, and the repeatability check now covers all
four scenarios; all 23 automatic checks pass. Three planted changes, all
caught (one only after I fixed the plant itself).

## P8.1 Benchmark configs

Phase 8 starts: measuring speed honestly. First, the test scenes: the same
rubble field at **50, 100, 250 and 500 objects**, with the robot driving
through the middle. The field grows with the number of objects so it's
equally crowded at every size; only the count changes. One script writes
all four, and a test makes sure nobody edits them by hand.

![50 and 500 objects, before and after the robot drives through](demos/P8.1-bench-scenes.png)

Animation: [P8.1-bench-500.gif](demos/P8.1-bench-500.gif).

A first, rough look: ten times the objects costs about four times as much
per tick (0.34 ms at 50, 1.48 ms at 500, in the slower debug build).

**Tests:** a new check (all 24 pass). Three planted changes, all caught.

## P8.2 Benchmark mode

A new `--benchmark` option times a scenario properly: one simulation step
per frame, the first 120 steps thrown away as warm-up, no waiting for the
screen, and the graphics card waited for so drawing time is real. With
`--headless` it times the simulation alone; without, it also draws every
frame (invisibly, so it never opens a window). It prints the final state
fingerprint too, proving it measured the real simulation.

![Simulation only vs with drawing, at each size](demos/P8.2-benchmark.png)

At 500 objects the simulation takes 0.66 ms a step and drawing brings the
frame to 3.6 ms (debug build): drawing is the bigger cost.

**Try it:** `./build/rubblesim --scenario configs/bench_500.json
--benchmark`

**Tests:** 2 new unit tests and a new check; all 25 automatic checks pass.
Four planted bugs: three caught, one (render time) only becomes testable
with the CSV in the next task.

## P8.3 CSV output

The benchmark can now save **every frame** to a spreadsheet file
(`--csv FILE`): how long each part took (simulation, its two halves,
drawing), how much work there was (awake objects, contacts, draw calls),
and on every row which scene, seed, build and computer it was.

![Every frame of the 500-object run](demos/P8.3-csv.png)

The plot already shows something useful: the simulation's cost follows
how many objects are awake, but drawing costs about 3 ms all the time
because it makes **one draw call per object** (509). That's a strong hint
for P8.6, fixing the worst slowdown.

**Try it:** `./build/rubblesim --scenario configs/bench_500.json
--benchmark --csv bench.csv`

**Tests:** 4 new unit tests, and the benchmark check now reads the CSV;
all 25 automatic checks pass. Four planted bugs, all caught, including the
one P8.2 couldn't catch yet.

## P8.4 Summaries

Each benchmark now ends with the numbers people quote: **average frames
per second**, the **typical frame** (p50: half are faster), the **slow
tail** (p95: 1 frame in 20 is slower), the **worst frame**, and averages
of where the time and work went.

![1,200 frames and the lines the summary draws through them](demos/P8.4-percentiles.png)

For 500 objects with drawing: 255 fps, typical frame 3.7 ms, 1 in 20 over
5.4 ms, worst 14.7 ms (debug build).

The percentile maths is checked three ways: worked examples, properties
over random data, and against Python's own statistics on the same file.
One planted bug (reading one past the end of a list) slipped past all of
them because it gave the right answer by luck; a new test built with a
memory checker (AddressSanitizer) catches it.

**Try it:** `./build/rubblesim --scenario configs/bench_500.json
--benchmark`

**Tests:** 5 new unit tests, a sanitized test build, and the Python
comparison; all 26 automatic checks pass. Six planted bugs, all caught.

## P8.5 Run script

One command now runs every benchmark properly:
`scripts/run_benchmark.sh`. It builds the fast (Release) version, runs
each size with and without drawing three times, and saves every frame
plus a one-line summary per run.

![Where a frame goes, in the fast build](demos/P8.5-release.png)

The first real numbers (fast build, median of 3 runs):

| Objects | Simulation per step | Whole drawn frame | Draw calls |
| --- | --- | --- | --- |
| 50 | 0.008 ms | 0.38 ms | 59 |
| 500 | 0.040 ms | 1.07 ms | 509 |

The simulation is 16 times faster than in the debug build, and drawing is
now 96% of every frame, growing with the number of draw calls (one per
object). That makes the next task's target clear.

**Tests:** 2 new unit tests and a check that runs the script quickly; all
27 automatic checks pass. Four planted bugs in the script, all caught.

## P8.6 Fix the worst hotspot

The profiler confirmed what the benchmarks hinted: most of each frame was
spent asking the graphics card to draw objects **one at a time** (509
requests for 500 objects). Now similar objects are drawn together, **all
copies in one request**: 5 requests per frame whatever the number of
objects ("instanced rendering").

![Before and after](demos/P8.6-instancing.png)

At 500 objects a frame went from 1.06 ms to 0.44 ms: **2.4 times faster**,
and it now barely grows as objects are added. The pictures are
**byte-for-byte identical** to before (seven scenes compared).

**Tests:** 3 new unit tests and a check that 50 and 500 objects need the
same number of draw calls; all 28 automatic checks pass. Four planted bugs,
all caught.

## P8.7 Record results

Phase 8 is finished. The README now has a **performance table generated
from the real benchmark runs**, and one command (`scripts/run_benchmark.sh`)
reruns everything and rewrites the table. A test fails if the table ever
disagrees with the saved results.

![Final results](demos/P8.7-results.png)

In short (fast build, your M4): 500 objects simulate in 0.04 ms a step
and draw in 0.44 ms a frame; even the worst frame took 0.8 ms, far inside
the 16.7 ms a 60 fps game allows.

**Tests:** a new check that the README matches the results; all 29
automatic checks pass.

## P9.1 Offscreen framebuffer (the sensor camera)

Phase 9 starts: saving what a robot would "see". First, the **sensor**: a
fixed camera with its own picture size (640 × 480 unless the scenario says
otherwise), drawn invisibly, so what it saves never depends on the window's
size, view or debug drawing. Each scenario gets a sensor that sees its whole
floor; a scenario can place its own.

![The sensor's view of four scenarios](demos/P9.1-sensor.png)

Animation: [P9.1-sensor.gif](demos/P9.1-sensor.gif).

**Try it:** `./build/rubblesim --scenario configs/stack_collapse.json
--screenshot window.ppm --sensor sensor.ppm --ticks 600`

**Tests:** 4 new unit tests and a picture check (a red crate exactly in
the centre, a blue one to its right, unchanged whatever the window shows);
all 30 automatic checks pass. Six planted bugs, all caught.

## P9.2 RGB export

The sensor's picture is now saved as a **PNG**, the right way up. (The
graphics card hands pictures back bottom row first; files expect the top
row first, so every export is flipped once, in tested code.)

![As the graphics card returns it, and as saved](demos/P9.2-flip.png)

Animation: [P9.2-rgb.gif](demos/P9.2-rgb.gif) (the narrow path as a
series of exported PNGs).

**Try it:** `./build/rubblesim --scenario configs/narrow_path.json
--screenshot window.ppm --sensor sensor.png --ticks 600`

**Tests:** 2 new unit tests and an extended picture check; all 30
automatic checks pass. Four planted bugs, all caught (one only after I made
the check stricter about file types).

## P9.3 Depth export

The sensor can now save **how far away every pixel is**, the way a robot's
depth camera does: exact millimetres in a 16-bit image (0 where nothing
was hit), plus a preview picture where nearer is brighter. The graphics
card stores depth in a squashed, non-linear form, so it's converted back
to real distances first.

![Colour and depth of the same moment](demos/P9.3-depth.png)

Animation: [P9.3-depth.gif](demos/P9.3-depth.gif) (the stack collapse in
depth).

To prove the distances are right without trusting the renderer, a test
works out the true distance of 287 pixels by hand-written geometry: the
export agrees to within half a millimetre.

**Try it:** `./build/rubblesim --scenario configs/pipe_plank_jam.json
--screenshot window.ppm --sensor colour.png --depth depth.pgm --ticks 400`

**Tests:** 6 new unit tests and the geometry check; all 31 automatic
checks pass. Six planted bugs, all caught.

## P9.4 Object ID mask

The sensor can now save **which object every pixel shows**: an image of
object numbers (0 for nothing), plus a preview where each object has its
own colour. This is the "labels" a robot's vision system learns from. The
numbers are exact, even at the edges between objects, and the mask lines
up perfectly with the colour picture.

![Colour and object mask](demos/P9.4-ids.png)

Animation: [P9.4-ids.gif](demos/P9.4-ids.gif) (the pipe and plank jam,
object by object).

**Try it:** `./build/rubblesim --scenario configs/random_room.json
--screenshot window.ppm --sensor colour.png --ids ids.pgm --ticks 300`

**Tests:** 4 new unit tests and a check that every red pixel belongs to
the red crate and every value is a real object; all 32 automatic checks
pass. Five planted bugs: four caught; one can't be caught on this computer
(the graphics driver forgives it), so the code avoids it by following the
rules strictly.

## P9.5 Occupancy export

The floor map can now be saved as a picture, **without any window or
graphics card**: one pixel per 10 cm square, coloured free, occupied,
robot or cleared, north at the top. This is the kind of map a robot's
planner works from.

![The four scenarios' maps](demos/P9.5-occupancy.png)

Animation: [P9.5-occupancy.gif](demos/P9.5-occupancy.gif) (the narrow
path's map as the robot drives).

**Try it:** `./build/rubblesim --scenario configs/blocked_doorway.json
--headless --occupancy map.png`

**Tests:** a new check that runs with no window at all; all 33 automatic
checks pass. Four planted bugs: three caught (one only after I added an
asymmetric test, since the doorway scene looks the same upside down); one
turned out harmless.

## P9.6 Contact heatmap

A new top-down picture shows **where the pushing happened** over a whole
run: every floor square adds up how hard things pushed on each other above
it, from black (nothing) through red and yellow to white (hardest). It
needs no window either.

![Heatmaps of the four scenarios](demos/P9.6-heatmap.png)

Animation: [P9.6-heatmap.gif](demos/P9.6-heatmap.gif) (the doorway's
heatmap building up as the robot works).

The narrow path's hottest square is 40 times hotter than the doorway's:
that's where the pile jammed between the walls while the robot kept
pushing.

**Try it:** `./build/rubblesim --scenario configs/narrow_path.json
--headless --heatmap heat.png`

**Tests:** 3 new unit tests and a new check; all 34 automatic checks
pass. Five planted bugs, all caught.

## P9.7 Pose and contact JSON

For any frame, the program can now save **every object's exact position,
rotation, speed and properties**, and **every contact** (which two objects,
where, which way and how hard), as JSON files any program can read. The
fields follow the project-scope PDF.

![The JSON files drawn back over the sensor's picture](demos/P9.7-json.png)

The picture above is made from the files alone: object numbers (blue) and
contact points (red) land exactly on the objects, so the numbers are
right.

**Try it:** `./build/rubblesim --scenario configs/stack_collapse.json
--headless --ticks 400 --poses poses.json --contacts contacts.json`

**Tests:** 5 new unit tests and a check of a real run's files (two runs
give byte-identical files); all 35 automatic checks pass. Five planted
bugs, all caught.

## P9.8 Metadata

Every export can now come with a **metadata.json** that explains it:
which scenario and seed, how many objects of each shape, the robot's
blade, the timestep and frame number, the camera's exact settings
(including the numbers vision tools use to turn pixels into 3D points),
and a list of every file written.

![Object mask with poses projected using only the metadata's camera](demos/P9.8-metadata.png)

The picture proves the camera numbers are right: using only the
metadata, each object's position (from the poses file) lands on that
object in the mask (white crosses; 21 of 23, the other two are hidden
behind something).

While checking against the PDF, I found its contact-file field names
differ from the ones I used in P9.7, so I renamed them to match.

**Tests:** 2 new unit tests and a new check; all 36 automatic checks
pass. Five planted bugs, all caught.

## P9.9 Output layout

One command now writes a **whole dataset folder** in the layout your
PDF describes:

- `output/scenario_0001/` (or the next unused number) with the
  metadata, the replay that recreates the run, and a timing table;
- for each chosen frame: the camera picture, depth, object mask, floor
  map, contact heatmap, poses and contacts, each in its own folder and
  named by frame number.

![The export folder and frame 600's seven outputs](demos/P9.9-output-layout.png)

Depth and object masks are now 16-bit PNGs, like real depth datasets:
the values are exactly the same, and the files are about 30 times
smaller.

**Try it:** `./build/rubblesim --scenario configs/blocked_doorway.json
--export-frame 0 --export-frame 300 --export-frame 600`, then look in
`output/`.

**Tests:**
- 8 new unit tests and a new check, and all 37 automatic checks pass.
  - Exporting twice gives identical files.
  - Replaying the export's own recording gives identical files.
- Seven of eight planted bugs were caught. The eighth turned out to
  change nothing at all.

## P9.10 Sensor view

The app can now show **what the sensor sees, live**. Press **0** (or tick
"Sensor camera" under Overlays) and two things appear:

- a **magenta frustum** in the main view, the pyramid the sensor sees,
  with a small triangle marking the top of its picture;
- a **Sensor window** in the bottom-right corner, with four buttons:
  - **Camera:** the sensor's picture;
  - **Depth:** near is bright, far is dark;
  - **Object IDs:** each object in its own colour;
  - **Contacts:** the picture with this moment's contacts marked in
    red-orange. Bigger squares mean harder pushes.

![The frustum and the sensor window in contacts mode](demos/P9.10-sensor-view.png)

Animation: [P9.10-sensor-view.gif](demos/P9.10-sensor-view.gif) (the
doorway being cleared, with contact marks moving in the sensor window)

The window shows exactly what an export would save at that moment.
Reading pictures back from the graphics card makes the computer wait, so
the window updates 10 times a second, like a real depth camera.

**Try it:** `./build/rubblesim --scenario configs/blocked_doorway.json
--sensor-view contacts`. This one opens the window, so only run it when
you want to watch.

**Tests:** 6 new unit tests and a new picture check, and all 38
automatic checks pass. Seven planted bugs, all caught.

## P9.11 Export checks

Exports now **check themselves**. After writing a folder, the program
reads it back the way an outside tool would:
- every file is there and not empty;
- every file has the right fields and sizes;
- the files agree with each other. For example, every object in the
  object mask must also be in the poses file.

`--check-export` runs the same check on any export folder. Each export
also records how long every file took and how big it is.

![An export's costs and self-check, then two damaged files caught](demos/P9.11-export-checks.png)

The bottom of the picture shows two files I damaged on purpose. Both
problems are found and explained in plain words.

**What the costs show:** a whole frame takes about 22 ms in the fast
(Release) build. Most of that is compressing the PNG pictures, not
drawing them.

**Phase 9's finish line is met:** replaying a recording and exporting
twice gives byte-identical files, and every file passes the checks.

**Tests:**
- 7 new unit tests and a new check; all 39 automatic checks pass in both
  the debug and fast builds.
- Seven kinds of file damage are each caught, and seven planted bugs
  were all caught.

## P10.1 Visual pass

The first thing someone sees is now the scene, not the debugging tools:

- **Retro everywhere:** every demo has the cabin's plank floor and boarded
  walls, the robot, and pixel-art pieces. New pictures for concrete rubble,
  planks and pipes.
- **Clean start:** no debug drawing at first. `--show debug` (or the
  Overlays section, or keys 0–9) brings it back.
- **Compact panel:** narrower, with only the status, buttons and floor map
  open.
- **Framed start view:** each scenario starts with its action filling the
  space beside the panel.

**Nothing about the physics changed.** I checked this two ways. A new test
builds every demo with and without the new looks and finds the worlds
identical. Full runs before and after print the same results.

![Before and after: Blocked doorway and Stack collapse](demos/p101-visual-pass.png)

Animation: [p101-retro-doorway.gif](demos/p101-retro-doorway.gif) shows the
doorway run in the new look.

**Try it:** `./build/rubblesim --scenario configs/blocked_doorway.json`
(add `--show debug` for the debugging view, `--expand-panel` for the full
panel).

**Tests:**
- All 39 automatic checks pass.
- 4 new tests.
- 4 planted bugs were all caught.

## P10.2 Demo scripts

Each demo is now one command:

- `scripts/run_demo.sh doorway` opens the blocked doorway. The other demos
  are `stack`, `narrow`, `jam`, `objects` and `room`, and `--list` shows
  them all. Anything you add is passed on, for example `--show debug`.
- `scripts/export_demo_frames.sh doorway` runs the demo and records it.
  Then it saves 10 evenly spaced moments as a sensor dataset in `output/`:
  camera picture, depth, object ids, floor map, contact heat, poses and
  contacts. The dataset checks itself, and it keeps the recording it was
  made from.

![Four of the ten exported moments of the doorway run](demos/p102-export-demo-frames.png)

The doorway export took about 12 seconds in all, with each frame taking
about 22 ms.

**Tests:**
- A new automatic check runs both scripts for real. All 40 checks pass.
- 6 planted bugs were all caught.

## P10.3 Replay video

Any run can now become a video file:

- `scripts/make_video.sh stack` runs the stack collapse and records it.
  Then it draws every moment and saves `output/videos/stack.mp4`, which
  plays at real speed.
- It also works from a saved recording, and you can add options such as
  `--show debug` or `--panel`. So the same run can be filmed again with
  the debugging view, and the motion will be identical.

The pictures are taken at fixed moments of the simulation (every 4 steps
for 30 pictures a second), so the video is smooth even on a slow
computer. A 10-second video took about 10 seconds to make and is about
half a megabyte.

![A moment from the stack-collapse video, with contacts and trails](demos/p103-replay-video.png)

Animation: [p103-replay-video.gif](demos/p103-replay-video.gif) is 4 seconds
cut from that video.

**Tests:**
- A new automatic check proves each picture is exactly the simulation at
  its moment, and that the MP4 is a standard H.264 video. All 41 checks
  pass.
- 7 planted bugs were all caught.

## P10.4 Demo video

The demo video is made: 74 seconds following the scope's 13 steps, silent,
with pixel-style captions. One command makes it again:

`python3 scripts/make_demo_video.py`

It saves `output/videos/rubblesim_demo.mp4` (about 7 MB). The video
shows, in order:

1. the title;
2. the robot clearing the blocked doorway;
3. the same run slowed down with the debugging drawing;
4. the floor map from above;
5. the stack collapsing;
6. the replay, scrubbed back and seen from another camera;
7. the 500-object benchmark with its timings;
8. one exported sensor frame;
9. the measured table and the closing claim.

Every shot is the real simulation, drawn from saved runs.

![Nine moments of the demo video](demos/p104-demo-video.png)

Animation: [p104-demo-video.gif](demos/p104-demo-video.gif) shows 5
seconds of the debug shot.

**Tests:**
- New checks cover the camera and panel options and the caption
  lettering. All 42 checks pass.
- 5 planted bugs were all caught.

## P10.5 Technical docs

Three documents now explain how RubbleSim works:

- [architecture](../architecture.md): the parts and how one frame runs;
- [collision system](../collision_system.md): how objects find and push
  each other, on both engines;
- [replay system](../replay_system.md): how a run is recorded, replayed
  exactly and checked.

The README links to them. They are also the best summary to read first
when you start studying.

A new test keeps them honest. It checks every link and every file name,
and compares each number the documents quote with the code that sets it.
Part of its output:

```text
ok   collision_system.md says 'eight passes per step', sim/Solver.h agrees
ok   collision_system.md says 'under 5 cm/s for 0.5 s', sim/Sleep.h agrees
ok   replay_system.md says 'every 120 ticks', replay/Keyframes.h agrees
ok   replay_system.md says 'hash = 0xcbf29ce484222325', replay/StateHash.h agrees
all document checks passed
```

**Tests:**
- 48 of 48 document checks pass. All 43 tests pass.
- 4 planted mistakes were all caught: a wrong number, a broken link, a
  file name in the wrong case and a missing heading.

## P10.6 Results and limitations

Two new documents:

- [results](../results.md) has the three tables the project scope asks
  for, with what each one shows;
- [limitations](../limitations.md) lists everything RubbleSim simplifies
  or gets wrong, the measurement that shows it, and what would fix it.

The tables are made from saved measurements by one command
(`scripts/results_tables.py measure`), and a test fails if a table stops
matching its data. The scenario table:

| Scenario | Engine | Objects (free + static) | Contact pairs (peak / at end) | Settling time | Path cleared | Sim cost per tick |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Blocked doorway | Box (ours) | 22 + 7 | 17 / 10 | 6.36 s | 100.0% | 4 µs |
| Stack collapse | MuJoCo | 18 + 5 | 19 / 10 | 4.78 s | n/a (no path) | 162 µs |
| Narrow path | Box (ours) | 15 + 7 | 17 / 13 | 4.24 s | 81.4% | 3 µs |
| Pipe and plank jam | MuJoCo | 21 + 7 | 35 / 30 | 13.40 s | 49.7% | 517 µs |

The jam clearing only half is on purpose: the gap is narrower than the
pieces, so they wedge.

**Tests:**
- New checks cover the tables and how the program's reports are read.
- 6 planted bugs were all caught.

## P10.7 Technical report

The project now has one document that explains all of it:
[the technical report](../technical_report.md). It reads like a short
paper and takes about fifteen minutes. It covers:

- the problem;
- how the program is built;
- what each part does;
- how everything was measured;
- the results, including the speed-up story;
- what is simplified;
- how it was tested;
- what the project taught;
- what comes next.

It is the written form of the 10-minute interview pitch.

Its numbers are checked by a test against the saved measurements. For
example, the report's line "500 objects run at 2,214 drawn frames a
second" fails the test if a new benchmark measures something else.

![Nine moments from the demo video, one of the report's pictures](demos/p104-demo-video.png)

**Tests:**
- The document check now covers the report: links, pictures, 12
  measured numbers and the test counts.
- 5 planted mistakes were all caught.

## P10.8 README

The README, the project's front page on GitHub, is rewritten for the
finished project. It used to describe plans and had empty tables. It now
opens with a moving picture of the robot clearing the doorway, with the
contacts drawn. Then come:

- what the project does and why;
- a diagram of how it fits together;
- a short section and a picture for each part;
- the three measured tables;
- commands to build and run it, every one of which was run first;
- the keys;
- the tests;
- the honest limitations;
- what comes next.

![Top: frames of the README's moving picture. Bottom: the debug view, the floor map, a replay and the stack collapse](demos/p108-readme.png)

The tables are filled in from the measurements automatically. A test
checks every link, picture and section, and that every command-line
option the README mentions really exists.

**Tests:**
- 6 planted mistakes were all caught.
- Writing it also caught a wrong version number (MuJoCo 3 instead of 4.1)
  in the three earlier documents. All three are fixed.

## P10.9 License and CI

RubbleSim now has a license (MIT, as you chose), so others may legally
reuse the code. The README lists the separate terms of the borrowed art
and libraries.

It also has **continuous integration**. Every time the code is pushed,
GitHub will build it on Linux and on a Mac and run every test that
doesn't need a graphics card. Before pushing anything, I ran the same
steps on Linux in a container on this laptop. The project had never been
built anywhere but this Mac, and it turned up real problems:

- a missing `#include` that the Mac's compiler had hidden;
- four warnings that only Linux's compiler gives;
- two MuJoCo tests whose limits were too tight. A barrel rocked against
  a wall for 2.5 minutes before resting.
- the pipe-and-plank jam's "settles at 13.4 s" was a lucky quiet moment.
  Watched longer, a pipe on the heap keeps rocking. The results now say
  "still moving at 18 s", and the limitations page explains why.

```text
Linux (Ubuntu 24.04, GCC 13):  100% tests passed, 0 tests failed out of 17
macOS (full local build):      100% tests passed, 0 tests failed out of 45
```

The workflow runs on GitHub once the code is pushed, which waits for you.

## P10.10 Clean-machine check

The last task: pretend to be a newcomer. A new script makes a fresh copy
of the project and runs **every command in the README**, in order. That
covers building, the demos, recording and replay, benchmarks, exports,
the videos and the tests. Commands that would open the window run
without it.

The first try: 24 of 27 worked. The three failures were real:

- a test passed only in the debug build, not the optimised one (the
  rocking pipe found in P10.9);
- after re-measuring, the technical report still quoted the old numbers.

Both are fixed. The report's numbers now update with the measurements,
like the tables. The second try:

```text
27 of 27 commands worked
```

Every task in the plan is now done. To repeat the check at any time:
`scripts/clean_machine_check.py`.

## README, shorter, with a longer demo

You asked for a shorter, plainer README with a longer demo up front. The
README is now about 140 lines instead of 459. It opens with a 49-second
animation of the robot:
- clearing the doorway;
- pushing balls, barrels and crates;
- toppling a stack;
- jamming pipes and planks;
- then the debug view, the floor map and a replay.

`python3 scripts/make_readme_gif.py` makes the animation again from the
real simulation.

![One frame from each part of the new opening animation](demos/readme-v2-gif.png)
