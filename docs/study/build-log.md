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
