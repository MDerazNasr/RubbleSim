# Transforms and matrices

Used in: P1.4 (model matrix), P1.5 (camera), every draw call after that.

## The problem

Every box in RubbleSim is drawn from the **same** unit cube (P1.3): corners at
±0.5. A plank needs to be long and thin, lying at (3, 0.1, -2), turned 30°.
Something must turn "unit cube corner (0.5, 0.5, 0.5)" into "where that corner
of *this* plank is in the world". That something is the **model matrix**, built
from the object's `Transform` (position, rotation, scale).

The GPU then repeats this for millions of vertices per second, so it has to be
one cheap, uniform operation: multiply a 4×4 matrix by a 4-element vector.

## Spaces

| Space | Origin and axes | Example |
| --- | --- | --- |
| **Model (local) space** | The shape's own centre | Cube corner (0.5, 0.5, 0.5) |
| **World space** | The arena: floor at y = 0, Y up, metres | That corner of the plank, somewhere near (3, 0.1, -2) |
| **View (camera) space** | The camera at the origin looking down -Z | P1.5 |
| **Clip space** | What the GPU needs in `gl_Position` | P1.5 |

The **model matrix** goes model → world. The view and projection matrices
(P1.5) do the rest. A vertex shader computes
`gl_Position = projection * view * model * vec4(position, 1.0)`.

## The three basic transforms

Applied to a point **p**:

- **Scale** by s = (sx, sy, sz): multiply each coordinate: (sx·x, sy·y, sz·z).
  A unit cube scaled by (4, 0.2, 0.5) becomes a 4 m × 0.2 m × 0.5 m plank.
- **Rotate** by angle θ around an axis. Around Y, for example:
  x' = x·cos θ + z·sin θ, y' = y, z' = −x·sin θ + z·cos θ. Rotating (1, 0, 0) by
  +90° around Y gives (0, 0, −1). Positive angles turn counter-clockwise when you
  look down the axis towards the origin (right-hand rule: thumb along the axis,
  fingers curl the positive way).
- **Translate** (move) by t: add it: p + t.

## Why matrices

Scale and rotation are **linear**: each output coordinate is a weighted sum of
the input coordinates. Any linear transform in 3D can be written as a 3×3
matrix; applying it is a matrix–vector multiply. Applying two transforms one
after the other is the same as multiplying their matrices first, so a whole
chain collapses into **one** matrix, computed once per object, not per vertex.

Translation is *not* linear (it moves the origin), so it cannot be a 3×3 matrix.

### Homogeneous coordinates: the 4th number

Add a fourth coordinate **w** and use 4×4 matrices. With w = 1 a translation
becomes a matrix too:

```text
| 1 0 0 tx |   | x |   | x + tx |
| 0 1 0 ty | · | y | = | y + ty |
| 0 0 1 tz |   | z |   | z + tz |
| 0 0 0 1  |   | 1 |   |   1    |
```

- **Points** (positions) use **w = 1**, so they get translated.
- **Directions** (normals, velocities) use **w = 0**, so translation does not
  affect them: a direction has no position to move. Check: put w = 0 in the
  multiply above and tx, ty, tz drop out.

Now scale, rotation and translation are all 4×4 matrices and any chain of them
is one 4×4 matrix. (P1.5's perspective projection also uses w, to divide by
depth.)

## Order matters

Matrix multiplication is **not commutative**: A·B ≠ B·A in general. With column
vectors (GLM and OpenGL's convention), `M · p` applies M to p, and in
`A · B · p` the matrix **nearest p acts first**: B, then A.

The standard model matrix is

```text
M = T · R · S
```

read right to left: **scale first, then rotate, then translate**. Why:

- Scale first, while the shape is still centred on the origin and lined up with
  the axes, so "make it 4 m long in X" means along the shape's own length.
- Rotate second, around the shape's own centre (still at the origin).
- Translate last, so moving the object doesn't change how it rotates or scales.

Get it wrong and things orbit the world origin instead of spinning in place, or
stretch along the world axes instead of their own. Example with t = (1, 2, 3),
90° around Y, s = (2, 1, 1), applied to the point (1, 0, 0):

| Order | Result |
| --- | --- |
| T·R·S (correct) | (1, 2, 1): scaled to (2,0,0), turned to (0,0,−2), moved |
| S·R·T (wrong) | (6, 2, −2): moved first, then the move itself got rotated and stretched |

### Three rotation angles: Euler angles

`Transform::rotationRadians` holds three angles, around X, Y and Z. Applying
them is again an order choice. RubbleSim uses **X first, then Y, then Z**:
`R = Rz · Ry · Rx`. Different engines pick different orders; what matters is to
choose one, document it and test it. (Euler angles have a known flaw, **gimbal
lock**: at some angles two axes line up and one degree of freedom is lost. That
is why engines store orientation as **quaternions**. RubbleSim V1 doesn't rotate
bodies dynamically, so Euler angles are enough. This is a good interview
follow-up to have ready.)

### What scaling can't do: capsules (P4.9)

Scaling stretches everything in the mesh by the same factor along an axis.
That's fine for a box or a cylinder (a longer cylinder is a stretched short
one) and for a ball scaled equally every way. It is **wrong for a capsule**:
a capsule 2 m long isn't a 1 m capsule stretched, because its round ends stay
round. Stretching one mesh would turn the ends into ovals (an ellipsoid
"pill"). The usual fixes: build a mesh for each proportion, or draw the
capsule from **pieces**, each with its own model matrix: a cylinder for the
straight part and a ball at each end. RubbleSim draws pieces (P4.9).

### Building a ball: the UV sphere (P4.9)

A "UV sphere" is built like a globe: lines of latitude (rings, pole to pole)
and longitude (segments, around). Each vertex is
`(sin φ cos θ, cos φ, sin φ sin θ) × radius`, where φ goes 0 → π from the
top pole and θ 0 → 2π around; its normal is the same direction (on a ball,
"out" is "away from the centre"), which makes the shading smooth. Each
patch between two rings and two segments is two triangles, except at the
poles, where one of the two has no area. The alternative, an **icosphere**
(a subdivided 20-sided solid), spreads triangles more evenly but has no
simple grid; UV spheres are the common default.

## GLM, the maths library

GLM copies GLSL's types and functions in C++:

| GLM | Meaning |
| --- | --- |
| `glm::mat4` | 4×4 float matrix. `glm::mat4(1.0F)` is the **identity** (changes nothing) |
| `glm::vec4(x, y, z, w)` | 4-component vector; `glm::vec4(p, 1.0F)` turns a vec3 point into one |
| `glm::translate(m, t)` | Returns `m · T(t)` |
| `glm::rotate(m, angle, axis)` | Returns `m · R(angle, axis)`; angle in radians |
| `glm::scale(m, s)` | Returns `m · S(s)` |
| `m * v` | Matrix–vector multiply |

Note that each function multiplies the new matrix on the **right**. So calling
translate, then rotate, then scale on the identity builds `T · R · S`, the right
order, even though it reads "translate first". That surprises everyone once.

GLM stores matrices **column-major** (column by column in memory), which is
what OpenGL expects, so a `glm::mat4` can be sent to a shader directly.

## Models made of parts: parent and child transforms (P7.7)

The robot is twelve boxes, a cylinder and a ball that move together with
the blade. Each part is placed **relative to its parent** (here, the
blade), then the parent's transform takes it into the world:

```text
world position = parent position + parent rotation * local position
world rotation = parent rotation * local rotation
```

That is the composition of transforms from "Order matters" (parent ×
child), written out for position and rotation. Turn the blade a quarter
turn and every part turns with it about the blade's centre, without any
part knowing the blade's heading. This is a **scene graph** (or
**transform hierarchy**): game engines, robot description formats (URDF:
links and joints) and animation skeletons all work this way, with chains
several levels deep (blade → body → arm → hand).

Two more tools the robot needs:

- **Pointing a part along a direction:** an arm is a box whose long side
  (its local +y) must point from shoulder to hand. The turn that takes +y
  to a direction d is about the axis +y × d by the angle between them
  (`atan2(|+y × d|, +y · d)`, robust even near 0° and 180°).
- **Turning about a pivot:** leaning turns the upper body about the hips,
  not about the world's origin: `pivot + turn * (point − pivot)`.

## How to say it in an interview

> "Each object stores position, Euler rotation and scale. I build its model
> matrix as T·R·S, so with column vectors the vertex is scaled first, then
> rotated about its own centre, then translated into the world. I use 4×4
> homogeneous matrices so translation composes with the linear parts, with
> w = 1 for points and w = 0 for directions. Rotation order is X, then Y, then
> Z, and it's pinned by unit tests. For dynamic rotation I'd move to
> quaternions to avoid gimbal lock."

Likely follow-ups: why 4×4 and not 3×3; what goes wrong with S·R·T; how normals
are transformed under non-uniform scale (with the **inverse transpose** of the
model matrix: a P1.8 topic); row- vs column-major.
