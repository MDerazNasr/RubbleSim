# Quiz: Phase 1 (3D scene)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note.

Lessons: [P1.1](../lessons/P1.1-shader-class.md) ·
[P1.2](../lessons/P1.2-mesh-class.md) ·
[P1.3](../lessons/P1.3-box-primitive.md) ·
[P1.4](../lessons/P1.4-model-matrix.md) ·
[P1.5](../lessons/P1.5-camera.md) ·
[P1.6](../lessons/P1.6-draw-3d-cube.md) ·
[P1.7](../lessons/P1.7-camera-controls.md) ·
[P1.8](../lessons/P1.8-basic-lighting.md) ·
[P1.9](../lessons/P1.9-floor-grid.md) ·
[P1.10](../lessons/P1.10-cylinder-primitive.md) ·
[P1.11](../lessons/P1.11-renderer-class.md) · Concept notes:
[transforms-and-matrices.md](../concepts/transforms-and-matrices.md),
[camera-and-projection.md](../concepts/camera-and-projection.md),
[lighting.md](../concepts/lighting.md)

## P1.1 Shader class

**Q1.1a** What do the vertex shader and the fragment shader each do, and what
happens between them?

> The **vertex shader** runs once per vertex and outputs its position
> (`gl_Position`); later it applies the model/view/projection matrices. Between
> them, fixed hardware **rasterizes**: it works out which pixels each triangle
> covers and interpolates the vertex outputs across the triangle. The
> **fragment shader** runs once per covered pixel and outputs its colour.

You:

**Q1.1b** Why do shader errors show up when the app starts rather than when C++
compiles?

> Shaders are GLSL source text that the **graphics driver** compiles at run time
> (`glCompileShader`). The C++ compiler never sees them. That is why `Shader`
> prints the driver's error log with the file name.

You:

**Q1.1c** *Interview:* What is RAII? Give an example from RubbleSim.

> Resource Acquisition Is Initialization: an object acquires a resource in its
> constructor and releases it in its destructor, which C++ runs automatically
> when the object goes out of scope, even on early return or exception. So the
> resource can't leak. Example: `Shader` owns a GPU program and calls
> `glDeleteProgram` in its destructor; `Mesh` does the same for its buffers.

You:

**Q1.1d** Why is `Shader` move-only? What goes wrong if it can be copied?

> A copy would hold the same program number, so both destructors would delete
> it: a **double free** (the second delete may even remove a program created
> later with the same number). Moving transfers ownership: the new object takes
> the number and the old one is set to 0 (`std::exchange`), and deleting 0 does
> nothing.

You:

**Q1.1e** What is the rule of five?

> If a class needs a custom destructor, it almost certainly needs to define (or
> delete) the other four special members too: copy constructor, copy
> assignment, move constructor, move assignment. `std::unique_ptr` is the
> standard example of "destructor + deleted copy + move".

You:

**Q1.1f** Why mark a move constructor `noexcept`?

> It promises the move never throws. `std::vector` only moves elements when it
> grows if the move is `noexcept` (so a failure mid-resize can't lose data);
> otherwise it copies, and for a move-only type it can't. It is also simply
> true: moving two integers can't fail.

You:

**Q1.1g** *Interview:* `std::optional` vs exceptions vs an "invalid" object for
reporting failure: trade-offs?

> **optional**: failure is visible in the return type and the caller must check;
> no exception machinery; but it carries no reason (RubbleSim prints the reason
> when it happens). **Exceptions**: carry a reason and can't be ignored, but the
> cost and control flow are hidden, and many game engines turn them off.
> **Invalid object**: simplest to write, but every use must remember to check
> `isValid()`, and forgetting is silent. RubbleSim uses optional plus a private
> constructor, so every `Shader` that exists is valid.

You:

**Q1.1h** Why must `shader.reset()` run before `glfwTerminate()`?

> GL objects can only be deleted while their OpenGL context exists;
> `glfwTerminate()` destroys the context. RAII decides *when* cleanup runs in a
> scope; you still choose the order of scopes.

You:

## P1.2 Mesh class

**Q1.2a** What are a VBO, an EBO and a VAO? Which one stores the vertex layout?

> **VBO**: the vertex bytes in GPU memory. **EBO**: the indices, saying which
> vertices form each triangle. **VAO**: the **layout** (attribute 0 is 3 floats
> at offset 0, stride 24…) plus which buffers to use. Draw = bind the VAO, call
> `glDrawElements`.

You:

**Q1.2b** Why draw with indices?

> Each vertex is stored once and referenced by several triangles: less memory
> and upload, and the GPU can reuse vertices it has already processed.

You:

**Q1.2c** What are stride and offset in a vertex layout?

> The GPU reads the buffer as raw bytes. **Stride** = bytes from one vertex to
> the next (`sizeof(Vertex)`, 24). **Offset** = where an attribute starts inside
> one vertex (`offsetof(Vertex, normal)`, 12). Computing them from the struct
> keeps the layout right if `Vertex` changes.

You:

**Q1.2d** *Interview:* Why upload mesh data once rather than every frame?

> Moving data from CPU to GPU is slow compared to drawing. Static geometry is
> uploaded once (`GL_STATIC_DRAW`); each frame only binds and draws. Per-frame
> uploads are a classic performance mistake.

You:

## P1.3 Box primitive

**Q1.3a** Why do all boxes share one unit-cube mesh?

> Size, position and rotation come from each object's `Transform` (its model
> matrix), so one mesh serves every box: one upload, less memory, and later
> instanced drawing (many boxes in one draw call).

You:

**Q1.3b** What is a normal? Why does a flat-shaded cube need 24 vertices, not 8?

> A **normal** is a unit vector perpendicular to the surface, used for lighting.
> A cube corner belongs to three faces with three different normals, but a
> vertex has one normal, so each face gets its own 4 vertices: 6 × 4 = 24.
> Smooth shapes (spheres) can share vertices because their normals are shared.

You:

**Q1.3c** *Interview:* What is winding order, how does the cross product reveal
it, and what is back-face culling?

> Winding is the order a triangle's corners are listed in; counter-clockwise
> seen from the front is OpenGL's convention. `cross(b − a, c − a)` points out
> of the front side (right-hand rule), so a test can compare it with the face
> normal. **Back-face culling** lets the GPU skip triangles facing away from the
> camera, about half of a closed shape's triangles.

You:

**Q1.3d** Why test geometry generation without a GPU?

> It is pure CPU code in the core, so tests check its properties (counts,
> extent, unit outward normals, winding) in milliseconds, on any machine. Most
> "rendering bugs" are geometry bugs that a test finds faster than your eyes.

You:

## P1.4 Model matrix `[core]`

**Q1.4a** Why 4×4 matrices for 3D? What does `w` do for points and directions?

> Scale and rotation fit in a 3×3 matrix, but translation is not linear (it
> moves the origin), so it doesn't. A fourth coordinate makes it a matrix too,
> so a whole chain collapses into one matrix. Points use w = 1 and get
> translated; directions use w = 0 and don't.

You:

**Q1.4b** In what order do scale, rotation and translation act on a point, and
why?

> Scale, rotate, translate: M = T·R·S with column vectors. Scaling first
> stretches along the object's own axes; rotating while it is still at the
> origin spins it around its own centre; translating last just places it.

You:

**Q1.4c** Why does the code call `translate` first and `scale` last?

> Each GLM function multiplies its matrix on the right, so the calls build T·R·S
> from left to right. The matrix nearest the point (the last call) acts first.

You:

**Q1.4d** Position (1, 2, 3), 90° about Y, scale (2, 1, 1). Where does (1, 0, 0)
go?

> Scale → (2, 0, 0). Rotate → (0, 0, −2). Translate → (1, 2, 1).

You:

**Q1.4e** Why does `modelMatrix` live in `rubblesim_core`, not the app?

> It is pure maths with no OpenGL. The core can use it for collision and export,
> and tests can check it without a GPU.

You:

**Q1.4f** *Interview:* Your object orbits the world origin when you rotate it
instead of spinning in place. What's wrong?

> Translation is applied before rotation (R·T instead of T·R), so the rotation,
> which is always about the origin, swings the moved object around. Rotate
> first, then translate. If the order is right, check that the mesh is centred
> on its own origin.

You:

**Q1.4g** *Interview:* What is gimbal lock and how would you avoid it?

> With three Euler angles, when the middle rotation reaches ±90° the first and
> last axes line up, so two angles do the same thing and one degree of freedom
> is lost. In RubbleSim's order (X, Y, Z) that is Y = ±90°. Store orientation as
> a quaternion to avoid it; quaternions also interpolate smoothly. RubbleSim V1
> doesn't rotate bodies dynamically, so Euler angles are enough.

You:

**Q1.4h** *Interview:* Why a free function and a const reference?

> The free function keeps `Transform` plain data and needs no private access; a
> member function would also be fine. The const reference avoids copying 36
> bytes and promises not to modify the caller's object.

You:

**Q1.4i** Swapping `translate` and `scale` breaks only one test. Why, and what
does that teach?

> The other tests use translation or scale alone, and with the other part left
> at identity the order makes no difference. Only a test combining non-trivial
> parts can pin the order.

You:

## P1.5 Camera `[core]`

**Q1.5a** What does each matrix in projection · view · model do, and what
happens after?

> Model: model → world. View: world → view (relative to the camera). Projection:
> view → clip space. Then the GPU clips, divides by w to get normalized device
> coordinates, and the viewport maps those to pixels.

You:

**Q1.5b** Why is the view matrix the inverse of the camera's model matrix?

> The GPU's viewer is fixed at the origin looking down −Z. Moving the camera one
> way looks the same as moving the whole world the opposite way, so we undo the
> camera's pose for every point.

You:

**Q1.5c** *Interview:* Derive `lookAt` from eye, target and up.

> f = normalize(target − eye), r = normalize(cross(f, up)), u = cross(r, f). The
> rows are r, u and −f, and the last column holds −r·eye, −u·eye and f·eye. It
> fails when f is parallel to up, because the cross product is zero.

You:

**Q1.5d** *Interview:* How does a matrix make distant things smaller, when it
can't divide?

> The projection's last row copies the view distance into w (w = −z). The GPU
> then divides x, y and z by w: the perspective divide.

You:

**Q1.5e** *Interview:* Two distant surfaces flicker. What is it and how do you
fix it?

> Z-fighting: their depths round to the same value. Perspective depth depends on
> 1/distance, so precision clusters near the near plane. Move the near plane out
> first; also separate the surfaces, use a polygon offset, or use a reversed-Z
> floating-point depth buffer.

You:

**Q1.5f** Why use the framebuffer size and not the window size?

> The framebuffer is in pixels, which `glViewport` needs; the window size is in
> screen units, and on a Retina display it is half as big each way. Using one
> source for both keeps them consistent.

You:

**Q1.5g** What is 1280 / 720 in C++, and how does the code avoid the problem?

> 1: dividing two ints drops the fraction. Converting with `static_cast<float>`
> before dividing gives 1.78. Converting the result afterwards is too late.

You:

**Q1.5h** *Interview (robotics):* How does this relate to a real camera's
extrinsics and intrinsics?

> Extrinsics are the world → camera transform, like the view matrix. Intrinsics
> (focal length, principal point) play the projection's role: focal length in
> pixels = (height / 2) / tan(vertical FOV / 2). Vision convention is +Z forward
> and y down, so converting to OpenGL flips y and z.

You:

**Q1.5i** A planted integer-division bug passed the first aspect test. Why?

> It used 1600×800, whose ratio is a whole number, so dropping the fraction
> changed nothing. Choose inputs where the likely bug gives a different answer.

You:

## P1.6 Draw a 3D cube

**Q1.6a** What is the difference between an attribute, a uniform and a varying?

> An attribute differs per vertex (position, normal). A uniform is constant for
> a whole draw call (the matrices). A varying is output by the vertex shader and
> interpolated for each fragment.

You:

**Q1.6b** *Interview:* How does a depth buffer work, and why clear it every
frame?

> It stores the depth of the nearest surface so far at each pixel; a fragment is
> kept only if it is nearer. Without clearing, last frame's depths would reject
> this frame's fragments.

You:

**Q1.6c** Does the depth buffer remove the need to sort objects?

> For opaque objects, yes (sorting front to back only saves work). Transparent
> objects must still be drawn back to front, because blending depends on order.

You:

**Q1.6d** *Interview:* How would you render without showing a window?

> Create an OpenGL context with a hidden window, then draw into a framebuffer
> object with colour and depth attachments and read it back with `glReadPixels`.
> Don't read the hidden window's own buffer: its pixels are undefined.

You:

**Q1.6e** The broken picture passed the first version of the test. Why, and what
fixed it?

> The test only checked that the program exited cleanly with no OpenGL error.
> Checking the result itself (size, corners, centre pixel) fixed it.

You:

## P1.7 Camera controls

**Q1.7a** How do yaw, pitch and distance become a camera position?

> Position = target + distance · (cos p · sin y, sin p, cos p · cos y):
> spherical coordinates around the target.

You:

**Q1.7b** Why is pitch limited to 89°?

> At 90° the view direction is parallel to the up vector, so `lookAt`'s cross
> product is zero and the view is undefined. Past it, the picture would flip.

You:

**Q1.7c** *Interview:* How do you make panning follow the cursor exactly at any
zoom?

> Convert screen units to metres at the target's depth: 2 · distance · tan(fov /
> 2) / window height. Then move the target along the camera's right and up
> directions by that amount, in the opposite direction to the drag.

You:

**Q1.7d** Why multiply the distance when zooming instead of subtracting?

> Each step changes the view by the same percentage, so it feels even at any
> distance, never reaches zero, and zooming in then out returns to the start.

You:

**Q1.7e** *Interview:* How do you call a C++ object's method from a C callback?

> Pass a plain function (or a lambda without captures) and get the object
> through a user-data pointer, here GLFW's window user pointer. The object must
> not move or be destroyed while the callback can run.

You:

**Q1.7f** Why is scrolling handled by a callback but the mouse buttons by
polling?

> A button has a current state to ask for. Scrolling is only reported as events,
> so they must be collected as they arrive.

You:

## P1.8 Basic lighting

**Q1.8a** How is the brightness of a face computed?

> Ambient + strength · max(n · l, 0), where n is the unit normal and l the unit
> direction to the light. The dot product is the cosine of the angle between
> them. The result multiplies the object's colour.

You:

**Q1.8b** *Interview:* Why can't you transform normals with the model matrix?

> Under uneven scale the result is no longer perpendicular to the surface. Use
> the inverse transpose of the 3×3 part: from (N·n)·(M·t) = 0 for every tangent
> t, NᵀM = I, so N = (M⁻¹)ᵀ. With rotation only, N equals M.

You:

**Q1.8c** What is the difference between a directional light and a point light?

> A directional light has the same direction everywhere and doesn't fade (the
> sun). A point light has a position, so its direction varies and its strength
> falls with distance squared.

You:

**Q1.8d** Why does the fragment shader normalize the normal again?

> Interpolating between vertices shortens it, and the normal matrix can change
> its length under scale. A wrong length would scale the brightness.

You:

**Q1.8e** *Interview:* How would you draw 10,000 boxes efficiently?

> They already share one mesh, but each needs its own draw call and uniforms.
> Use instancing: put matrices and colours in a per-instance buffer and draw
> them in one call. Then cull what is off screen. Measure in a Release build
> first.

You:

## P1.9 Floor grid

**Q1.9a** How does the GPU know whether indices mean lines or triangles?

> From the mode in the draw call: `GL_LINES` takes two indices per line and
> `GL_TRIANGLES` three per triangle. The buffers are the same.

You:

**Q1.9b** Why does the grid have its own shader?

> Lines have no surface normal, so lighting makes no sense, and the grid is
> already in world space, so it needs no model matrix. Separate simple shaders
> beat one shader with branches.

You:

**Q1.9c** *Interview:* Why do thin lines look jagged, and what helps?

> Aliasing: each pixel is either covered or not. Multisampling tests several
> points per pixel and averages. Other options are supersampling, post-process
> filters such as FXAA, or fading line edges in the shader.

You:

**Q1.9d** *Interview:* Startup loads two GPU resources and the second fails.
What must you do?

> Release the first while the OpenGL context still exists, then shut down.
> Relying on destructors alone would run them after the context is gone.

You:

**Q1.9e** Why does the picture test repeat the camera formulas in Python?

> It is an independent calculation. If it shared the C++ code, a bug there would
> move both the line and the expected pixel, and the test would still pass.

You:

## P1.10 Cylinder primitive

**Q1.10a** Why does the cylinder's side look round although it is made of flat
strips?

> Neighbouring strips share vertices whose normals point straight out. The GPU
> interpolates the normals, so the lighting changes smoothly. The outline still
> shows the segments.

You:

**Q1.10b** Why do the caps need their own vertices?

> The rim is a hard edge. A vertex has one normal, and the side needs an outward
> one while the cap needs one along Y.

You:

**Q1.10c** *Interview:* How can you check that a generated mesh is closed and
wound correctly?

> Sum the signed tetrahedron volumes dot(a, cross(b, c)) / 6 and compare with
> the known volume. For a convex shape around the origin, also check that each
> part is positive. A stricter check is that every edge is used by exactly two
> triangles, in opposite directions.

You:

**Q1.10d** A wrongly wound cap looks fine on screen. Why test for it?

> Back-face culling is off, so both sides are drawn. Once culling is on, the cap
> would vanish. Volume calculations would be wrong too.

You:

**Q1.10e** *Interview:* How do you choose the number of segments?

> Balance looks and cost: enough that the outline looks round at the closest
> distance, fewer for distant objects (level of detail). Measure with many
> objects in a Release build.

You:

## P1.11 Renderer class

**Q1.11a** *Interview:* Why separate the renderer from the simulation?

> Data flows one way: the renderer reads const data and can't change the
> simulation. So it can run headless, be tested without a GPU, and give the same
> result with or without a window.

You:

**Q1.11b** Why does a `DrawItem` hold a `Shape` and not a pointer to a `Mesh`?

> The simulation can then build the list without OpenGL, and no pointer can
> dangle. The renderer maps each shape to its mesh.

You:

**Q1.11c** What is the rule of zero, and how does `Renderer` follow it?

> A class whose members manage their own resources needs no destructor, copy or
> move code. `Renderer` holds `Shader` and `Mesh` objects, so the compiler makes
> it movable and not copyable.

You:

**Q1.11d** What causes z-fighting, and where did it appear?

> Two surfaces at almost the same depth, so rounding picks a different winner
> per pixel. The grid's outer lines lay exactly on the walls and looked dotted;
> 1 cm of separation fixed it.

You:

**Q1.11e** *Interview:* How do you refactor safely?

> Keep behaviour the same and have tests before starting. Here the picture
> test's existing crate and grid checks had to stay green while the drawing code
> moved.

You:
