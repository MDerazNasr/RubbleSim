# Camera and projection

Used in: P1.5 (camera), P1.7 (mouse controls), every draw call, P9.3 (depth
export). Read [transforms-and-matrices.md](transforms-and-matrices.md) first.

## The problem

Objects are placed in a 3D world in metres. The screen is a flat grid of pixels.
Two questions need answering for each point:

1. Where is it **relative to the viewer**? → the **view matrix**
2. Where does it land on the **picture**? → the **projection matrix**

```text
model space --model--> world space --view--> view space --projection--> clip space
   --divide by w--> normalized device coordinates (NDC) --viewport--> pixels
```

`clip = projection * view * model * vec4(position, 1)`. Your vertex shader does
those multiplies. The last two steps are done by the GPU itself.

## View matrix: move the world, not the camera

There is no camera on the GPU. It always looks down **−Z** from the origin. So
instead of moving a camera to (0, 0, 5), we move the whole world by (0, 0, −5).
The view matrix is therefore the **inverse** of the camera's own model matrix.

`glm::lookAt(eye, target, up)` builds it from three directions:

- **forward** f = normalize(target − eye)
- **right** r = normalize(cross(f, up))
- **true up** u = cross(r, f)

These are perpendicular unit vectors (an **orthonormal basis**). Each view
coordinate is "how far along that direction is the point from the eye?", a dot
product: x = r·(p − eye), y = u·(p − eye), z = −f·(p − eye).

**Where it fails:** if forward is parallel to up (looking straight down with up
= +Y), the cross product is zero and normalizing divides by zero: the matrix
fills with NaN. Orbit cameras stop just short of straight up and down.

## Perspective: far things look smaller

Similar triangles: a point at height y and distance d appears at height y / d.
A matrix can only add and scale; it can't divide by one of its inputs. The trick:
the projection matrix copies the distance into **w** (w_clip = −z_view), and the
GPU divides x, y and z by w afterwards. This is the **perspective divide**.

After it, everything visible is between **−1 and 1** on x, y and z: **normalized
device coordinates**. Triangles that cross the edge are cut (**clipped**) before
the divide, in clip space.

### The four inputs

| Input | Meaning | RubbleSim |
| --- | --- | --- |
| Vertical field of view | Angle from the bottom to the top of the picture | 60° |
| Aspect ratio | Width / height | From the framebuffer |
| Near plane | Nothing closer is drawn | 0.1 m |
| Far plane | Nothing further is drawn | 100 m |

Together they describe a **frustum**: a pyramid with its tip cut off. At distance
d the top edge is d·tan(fov/2) above the centre, and the right edge is that
times the aspect ratio. So y_ndc = y / (d·tan(fov/2)).

**Aspect ratio** stops a cube looking stretched in a wide window. Use the
**framebuffer** size (real pixels), not the window size (screen units). On a
Retina Mac a 1280×720 window has a 2560×1440 framebuffer. The ratio is usually
the same, but `glViewport` needs pixels, and using one source for both keeps them
consistent.

## Depth is not linear

NDC depth depends on 1/distance, not on distance, so most of the precision is
close to the near plane. With near 0.1 and far 100, half of the whole depth range
is used up by things closer than 0.2 m. Far away, two close surfaces can round to the same
depth and flicker: **z-fighting**. The fix is to push the **near** plane out;
pulling in the far plane helps very little. P9.3 has to undo this curve to
export depth in metres ("linearize").

## Perspective vs orthographic

**Orthographic** projection has no divide: size doesn't change with distance and
parallel lines stay parallel. Used for CAD, 2D and top-down maps.

## Going the other way: a 3D point to a pixel (P5.7)

The GPU does this for every vertex; doing it on the CPU lets you pin text
(drawn in 2D) to a point in the 3D scene:

1. **Clip space:** `clip = projection × view × (x, y, z, 1)`.
2. **Behind the camera?** `clip.w` is the point's distance in front of the
   camera. If it is zero or negative, stop: dividing by it would put the
   point on screen upside down, or at infinity.
3. **Perspective divide:** `ndc = clip.xyz / clip.w`, which runs from −1 to 1
   across the picture. Outside that range (or `ndc.z > 1`, past the far
   plane) the point is off screen.
4. **Viewport:** `pixel.x = (ndc.x + 1) / 2 × width`, and
   `pixel.y = (1 − ndc.y) / 2 × height`, flipped because NDC y points up
   but screen rows count down.

Use the size the 2D layer draws at: Dear ImGui works in window units, which
on a high-density display are half the framebuffer's pixels.

## A sensor camera, and from a point to a pixel (P9.1)

The window's camera is for people: it moves with the mouse and its size
is the window's. A robot's camera is **fixed**: mounted somewhere, pointing
somewhere, with a set resolution. RubbleSim's **sensor** is that second
camera: a position, a point to look at, a field of view, near and far
limits, and an image size (640 × 480 by default), drawn into its own
offscreen framebuffer so the window never affects it.

**From a world point to a pixel** is the same pipeline the GPU runs, done
on the CPU:

1. view matrix × point: into the camera's frame (camera at the origin,
   looking down −z);
2. projection matrix: into **clip space**; w holds the depth;
3. divide by w (**perspective divide**): normalised device coordinates,
   −1 to 1 across the picture; far things shrink here;
4. to pixels: x = (ndc.x + 1) / 2 × width, y = (1 − ndc.y) / 2 × height.

The flip in step 4 matters: in NDC, y points **up**; in image files, rows
count **down** from the top. Points behind the camera (w ≤ 0), nearer than
near, past far (|ndc.z| > 1) or outside the picture have no pixel.

This function is how later exports are checked: the object-ID mask
(P9.4) must show object 5 exactly where object 5's position projects.

## Camera intrinsics: the sensor as numbers (P9.8)

Robotics and vision tools describe a camera by its **pinhole
intrinsics**, four numbers in pixels:

- **fx, fy** (focal lengths): how many pixels one unit of sideways
  distance covers at one unit of depth. From the vertical field of view:
  fy = (height / 2) / tan(fov / 2); with square pixels fx = fy.
- **cx, cy** (principal point): where the optical axis hits the image,
  here its centre: (width / 2, height / 2).

With them, a point in the camera's frame (x right, y up, z forward) lands
on pixel u = cx + fx · x / z, v = cy − fy · y / z (minus: rows count down).
Plus the **extrinsics** (where the camera is and which way it looks) and
any tool can project the world into our images, or back-project a depth
pixel into 3D: X = (u − cx) · d / fx, Y = (cy − v) · d / fy, Z = d.

metadata.json records both, and the check uses them exactly that way:
projecting each object's centre from poses.json lands on that object in
the ID mask (21 of 23; two are hidden behind others).

## The frustum: what a camera can see (P9.10)

A camera sees a **frustum**: a pyramid with its tip at the lens and its
top cut off at the near plane. To draw it, we need the four corners of
the image at some distance `d` in front of the lens. The steps are:

1. Build the camera's own three directions, the same way the view matrix
   does:
   - **forward** points at the look-at point;
   - **right** is forward × world-up (the cross product), normalised;
   - **up** is right × forward.
2. Work out how big the image is at distance `d`:
   - half its height is `d · tan(fov / 2)`;
   - half its width is that height times width / height.
3. The four corners are the centre point (lens + forward · d) moved left
   or right by half the width and up or down by half the height.

We draw the lines from the lens to each corner, the rectangle at the
look-at distance, and a small triangle on the top edge. The triangle
shows which way is "up" in the picture, as Blender and RViz do.

To test it, take the point halfway from the centre to a corner and
project it. It must land a quarter of the way into the image from that
corner. This checks the frustum and the projection against each other.

**Reading the GPU back costs time.** `glReadPixels` makes the CPU wait
until the GPU has finished drawing, which is called a *pipeline stall*.
Normally the CPU queues up work and moves on while the GPU draws. The
live sensor view therefore refreshes 10 times a second, a common rate
for depth cameras and lidars, and reads back only what the chosen view
needs.

The professional fix is to avoid waiting:
- copy into a *pixel buffer object* (PBO), a GPU-side buffer;
- read it on a later frame, when the GPU has had time to finish.

## How to say it in an interview

> "Vertices go from model to world with the model matrix, to view space with the
> view matrix, which is the inverse of the camera's pose, and to clip space with
> the projection. Projection stores the view distance in w, and the GPU divides
> by it, which makes distant things smaller and puts visible points in a −1 to 1
> cube. Depth ends up depending on 1/z, so precision clusters near the near
> plane; I keep that plane as far out as I can to avoid z-fighting."

Robotics: a real camera's **extrinsics** are the view transform and its
**intrinsics** (focal length, principal point) play the role of the projection.
Focal length in pixels = (image height / 2) / tan(fov / 2). Vision code usually
looks down **+Z** with y down, so converting to OpenGL flips y and z.
