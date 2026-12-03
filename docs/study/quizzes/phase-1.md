# Quiz: Phase 1 (3D scene)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note.

Lessons: [P1.1](../lessons/P1.1-shader-class.md) ·
[P1.2](../lessons/P1.2-mesh-class.md) ·
[P1.3](../lessons/P1.3-box-primitive.md) ·
[P1.4](../lessons/P1.4-model-matrix.md) · Concept note:
[transforms-and-matrices.md](../concepts/transforms-and-matrices.md)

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

*Questions and answers are added when P1.4 is built.*
