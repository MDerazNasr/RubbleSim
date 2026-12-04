# Quiz: Phase 3 (collision and physics)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note.

Lessons: [P3.1](../lessons/P3.1-aabb-type.md) · Concept notes:
[collision-detection.md](../concepts/collision-detection.md)

## P3.1 AABB type

**Q3.1a** What does "axis-aligned bounding box" mean, word by word?

> **Box** with sides **aligned** to the world's x, y and z **axes** (it never
> rotates), **bounding** the object: it encloses all of it. Stored as a `min`
> and a `max` corner.

You:

**Q3.1b** *Interview:* Write the test for whether two AABBs overlap, and say
how many comparisons it needs at most.

> For each axis: if `a.max < b.min` or `b.max < a.min`, return false. After all
> three axes, return true. At most six comparisons, with an early out at the
> first gap. Boxes overlap only if their ranges overlap on **all** axes.

You:

**Q3.1c** Why does RubbleSim count touching boxes as overlapping?

> Resting contact is exact touching: a box on the floor has its bottom at the
> floor's top. If touching didn't count, the support would vanish as the box
> settled, it would sink in slightly, reappear, and jitter.

You:

**Q3.1d** *Interview:* How do you compute the AABB of a rotated, scaled box
without transforming its 8 corners?

> Take the 3×3 rotation-scale part M of the model matrix. The half-extent along
> world axis i is Σⱼ |Mᵢⱼ| × (local half size j); here the local half size is
> 0.5 on each axis. The AABB is position ± that.

You:

**Q3.1e** A unit cube is turned 45° about y. How wide is its AABB in x, and
why is that a problem for collisions?

> √2 ≈ 1.414 (half-width 0.707), 41% wider than the cube. Since RubbleSim
> collides shapes as their AABB, other objects stop at an invisible margin
> around turned objects. That's the accuracy we trade for simple, stable
> contacts.

You:

**Q3.1f** Why is the function called `merge` and not `union`? What is it used
for?

> `union` is a C++ keyword. Merge returns the smallest AABB enclosing both:
> per-axis min of the mins and max of the maxes. Uses: a box around a group
> (BVH nodes), or around an object's start and end positions in one tick.

You:

**Q3.1g** *Interview:* Min/max or centre/half-extents: which would you choose,
and why?

> Both are six floats. Min/max makes overlap tests and merging simplest;
> centre/half-extents makes moving a box (add to centre) and some contact maths
> simpler. Choose by what you do most: RubbleSim tests overlaps far more often
> than it moves boxes, so min/max.

You:

**Q3.1h** A test checks a rotated box's AABB with `==`. Why might it fail even
though the code is right?

> Floats can't represent cos(90°) as exactly 0 (it's about -4×10⁻⁸), so results
> are off by a tiny amount. Compare with a tolerance (`doctest::Approx`).

You:
