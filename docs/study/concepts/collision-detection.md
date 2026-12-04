# Collision detection

How a simulation finds out which objects touch. Phase 3 builds this up one
piece at a time; this note grows with it.

## The problem

Every tick the world must answer: which objects are touching, where, and how
deeply? Checking the exact shape of every object against every other object is
far too slow. With 500 objects there are 500 × 499 / 2 = 124,750 pairs, and an
exact test on each is expensive.

So physics engines work in two stages:

1. **Broadphase**: a cheap, rough test that throws away the pairs that clearly
   can't touch. It may keep a few pairs that turn out not to touch, but it must
   never throw away a pair that does.
2. **Narrowphase**: the exact (more expensive) test, only on the pairs that
   survived. It works out the contact: the direction to push apart, how deep
   they overlap and where.

Both stages in RubbleSim use the same simple shape: the axis-aligned bounding
box.

## Axis-aligned bounding boxes (AABBs)

An **AABB** is a box whose sides are parallel to the world's x, y and z axes.
It is stored as two points:

- `min`: the lowest x, y and z the object reaches,
- `max`: the highest x, y and z.

"Bounding" means it encloses the whole object. "Axis-aligned" means it never
turns: when the object rotates, its AABB doesn't rotate with it; it grows or
shrinks so it still encloses the object.

```text
 z
 ^     +-----------+   <- AABB (max corner top right)
 |     |    /\     |
 |     |   /  \    |   <- the object itself: a square turned 45 degrees
 |     |   \  /    |
 |     |    \/     |
 |     +-----------+   <- (min corner bottom left)
 +-----------------> x
```

### Why boxes that don't turn are so cheap

Two AABBs overlap **exactly when their ranges overlap on every axis**. On one
axis, the ranges `[a.min, a.max]` and `[b.min, b.max]` are apart if one ends
before the other starts:

```text
a.max < b.min   or   b.max < a.min      ->  apart on this axis
```

If they are apart on **any one** axis, the boxes are apart. Otherwise they
overlap. That's at most six comparisons, no square roots, no multiplication.

This is the simplest case of the **separating axis theorem** (SAT): two convex
shapes are apart if and only if there is a direction along which their shadows
(projections) don't overlap. For AABBs the only directions that need checking
are x, y and z.

### Touching

When `a.max == b.min` the boxes touch on a face but don't go into each other.
RubbleSim counts touching as overlapping (`<` above, not `<=`). A box resting on
the floor touches it exactly; if that didn't count, the world would think the box
had nothing under it.

### The AABB of a rotated box

Every RubbleSim object is a unit cube (from -0.5 to 0.5 on each axis) placed by
its transform: scaled, rotated, moved. To find its AABB:

- The 3×3 part of the model matrix has three columns. Column *i* is where the
  cube's own axis *i* points in the world, already stretched by the scale.
- Each corner is `centre ± 0.5 × column0 ± 0.5 × column1 ± 0.5 × column2`.
- The corner that reaches furthest along world x picks each sign so that term
  is positive. So the furthest reach in x is
  `0.5 × (|column0.x| + |column1.x| + |column2.x|)`. Same for y and z.

That gives the AABB without visiting the 8 corners. Real-time collision books
(Christer Ericson, *Real-Time Collision Detection*, section 4.2.6) give the same
formula.

### Merging (union)

The union of two AABBs is the smallest AABB containing both: the smaller of
each `min` and the larger of each `max`. It is used to make one box around a
group of objects, for example a whole pile, or an object's start and end
position in one tick.

## Contacts (the narrowphase)

For each pair the broadphase keeps, the narrowphase answers three questions:

1. **Which way?** The **normal**: a unit direction. Pushing the second object
   along it (or the first against it) separates them.
2. **How far?** The **penetration depth**: how far they must move apart along
   the normal to just touch. 0 means they are exactly touching.
3. **Where?** The **contact point**, where the push acts. Needed later for
   records and, in engines with rotation, for torque.

### For two AABBs

On each axis, the second box can get out two ways:

```text
push up   = a.max - b.min    (move b up the axis until its min passes a's max)
push down = b.max - a.min    (move b down until its max passes a's min)
```

The shorter of the two is that axis's **depth**. The axis with the smallest
depth is the cheapest way out, so it becomes the normal (±x, ±y or ±z), pointing
the shorter way. This is the **minimum translation vector** (MTV): the smallest
move that separates the boxes, the same idea SAT uses for any convex shapes.

```text
   +--------+
   |   a    |                depth on x: 0.2   <- smallest: normal = +x
   |     +--+-----+          depth on y: 0.8
   |     |##|     |          
   +-----+--+ b   |          ## = overlap region; its centre is the point
         +--------+
```

The contact point is the centre of the **overlap region**: the box from the
higher of the two minimums to the lower of the two maximums.

**Trap (caught by a test in P3.4):** the depth is *not* simply the width of the
overlap region. If a small box sits entirely inside a big one on some axis, the
region's width is the small box's width, but escaping takes longer: up to the
big box's edge. Use the push-out distances.

**Ties:** equal depths on two axes pick the first axis (x, y, z); equal centres
pick the positive direction. Always the same answer, so runs stay deterministic.

### Why the smallest axis is right (and when it's wrong)

For objects that sank in a little during one step, the smallest overlap is
almost always the direction they came from: a box falling onto another overlaps
a few millimetres in y and a lot in x and z. It goes wrong for fast objects that
went deep in one step (they can be pushed out the far side: **tunnelling**).
RubbleSim avoids that by capping speeds so nothing moves more than half the
thinnest object per tick (docs/PLAN.md, "Physics model").

## Shapes collide as boxes in RubbleSim

> **Update (2026-12-04, Phase 4):** this limit belongs to the box engine.
> Scenes can now choose MuJoCo, which has real rotation: towers tip, balls
> and pipes roll. See decision D38 and
> [rotation-and-mujoco.md](rotation-and-mujoco.md).

RubbleSim uses the AABB as the collision shape too, not just the broadphase
filter (docs/PLAN.md, "Physics model"). A cylinder, or a box turned 30°, collides
as the upright box around it. That costs some accuracy: a turned plank has an
invisible margin around it. In return contacts are simple and stable, and it
matches the "no rotation in V1" rule. Real engines use exact shapes in the
narrowphase (GJK, SAT on oriented boxes, and so on).

## How to say it in an interview

- "Collision detection is split into a broadphase, which cheaply rejects pairs
  that can't touch, and a narrowphase, which computes exact contacts for the
  rest."
- "An AABB is min and max corners. Two overlap if their intervals overlap on
  all three axes, which is the separating axis test with only the world axes to
  check. Six comparisons."
- "For a rotated box the AABB half-extent along each world axis is the sum of
  the absolute values of the rotation-scale matrix's row times the local half
  extents. No need to transform 8 corners."
- "I count touching as overlapping so resting contact is never missed."
- "For box contacts I take the axis of minimum penetration, using the push-out
  distance on each axis, as the normal; the point is the centre of the overlap
  region. It's the minimum translation vector, the same idea SAT uses."
