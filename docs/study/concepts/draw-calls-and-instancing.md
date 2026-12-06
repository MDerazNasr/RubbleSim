# Draw calls and instanced rendering

Used in: P8.6 (fixing the worst hotspot).

## The problem

The benchmarks showed drawing taking 96% of every frame, growing in step
with the number of objects: 509 draw calls for 500 objects. Why does the
**number** of draw calls matter, rather than the number of triangles?

## What a draw call costs

A **draw call** (`glDrawElements`) asks the GPU to draw one mesh. Before it
the program usually changes some **state**: which shader, which texture,
and **uniforms** (values the shader reads, like the model matrix and
colour). Each of these goes through the **driver** on the CPU, which checks
the state, builds commands and queues them. That CPU work is roughly fixed
per call, whether the mesh has 12 triangles or 12,000.

So 500 small crates cost 500 × (5 uniform changes + 1 draw), and the GPU,
which could draw them all in a blink, waits for the CPU. The profiler
(`sample` on macOS) confirmed it: about 64% of the benchmark's time was
inside `glDrawElements` in the driver, and another 20% setting uniforms.

## Instancing

Draw **many copies of one mesh in one call**: `glDrawElementsInstanced(...,
count)`. What differs per copy (its model matrix, normal matrix, colour)
moves out of uniforms into an **instance buffer**: an array with one entry
per copy, read by the vertex shader as attributes that advance **once per
copy** instead of once per vertex (`glVertexAttribDivisor(location, 1)`).

```text
before: for each object:  set 5 uniforms, bind texture, draw        (509 calls)
after:  group by (mesh, texture, tiling) -> 5 batches
        for each batch:   upload copies' data, bind texture, draw N  (5 calls)
```

In the shader a `mat4` attribute takes four locations (one per column), so
the model matrix uses 3–6, the normal matrix 7–9 and the colour 10.

**Batching key.** Copies in one call must share everything that isn't per
copy: the mesh, the texture and the tiling. So objects are grouped by
those; the order of first appearance keeps it deterministic.

**Streaming the buffer.** The instance data changes every frame. Calling
`glBufferData` with the new data each time **orphans** the old storage: the
driver hands out fresh memory, so the CPU never waits for the GPU to finish
reading last frame's copies.

## Did it change the picture?

It mustn't. Seven reference scenes rendered before and after are
**byte-for-byte identical**: the same matrices reach the same shader maths,
only by a different road.

## Alternatives

- **Merging meshes** into one big static mesh (good for scenery that never
  moves, useless for rubble that moves every frame).
- **Fewer state changes** by sorting draws by texture (helps, but still a
  call per object).
- **Multi-draw indirect** (one call, many meshes; needs OpenGL 4.3, macOS
  stops at 4.1).

## How to say it in an interview

> "Profiling showed the frame was CPU-bound in the driver: one draw call
> and five uniform updates per object. I batched objects by mesh, texture
> and tiling and drew each batch with glDrawElementsInstanced, moving the
> model matrix, normal matrix and colour into a per-instance vertex buffer
> with divisor 1, orphaned and refilled each frame. Draw calls went from
> 509 to 5, the 500-object frame from 1.07 ms to 0.45 ms, and reference
> screenshots stayed bit-identical."
