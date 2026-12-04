# Collision response: impulses

Used in: P3.5 (impulse solver), P3.6 (position correction), P3.7 (friction),
P3.8 (pusher), P3.13 (contact strength). Builds on
[collision-detection.md](collision-detection.md) (contacts) and
[integration.md](integration.md) (velocity, then position).

## The problem

Collision detection says two objects overlap, which way they should separate
and how deep they are. Response decides **what happens to their motion**: a
crate hit by the pusher must start moving, a box on another box must stop
falling, and a bouncy drum must bounce.

## Forces vs impulses

A force changes velocity gradually: gravity adds 0.08 m/s every tick. A
collision changes velocity almost instantly. Physics engines model it as an
**impulse**: a push applied in one instant.

```text
impulse J = mass x change in velocity        (units: N·s = kg·m/s)
change in velocity = J / mass = J x inverse mass
```

Newton's third law: the two objects get equal and opposite impulses along the
contact normal. Object B gets `+J·n`, object A gets `-J·n`.

## How big an impulse?

Look only at the **relative velocity along the normal**:

```text
v_rel = (v_B - v_A) · n          negative: closing, positive: separating
```

We want it to end at a **target** `v_target`: 0 for a resting or slow
contact, or `-e · v_rel` for a bounce (`e` = restitution). An impulse J changes
`v_rel` by `J · (1/m_A + 1/m_B)`, so

```text
J = (v_target - v_rel) / (1/m_A + 1/m_B)
```

- **Shared by inverse mass:** a 1 kg box hit by a 10 kg box gets ten times the
  velocity change. Static and kinematic objects have inverse mass 0: they never
  change, and the other object takes the whole correction. That is how walls
  and the pusher act as immovable.
- **Momentum is conserved:** A loses exactly the momentum B gains.
- **Only push:** J must be ≥ 0. A negative J would glue objects together.

### Restitution and the threshold

`e = 0` means stop dead (clay), `e = 1` a perfect bounce (ideal rubber). With
two objects RubbleSim takes the higher `e` (Box2D's choice). Below a closing
speed of 1 m/s nothing bounces: otherwise a box resting on the floor would
bounce on the tiny speed gravity gives it every tick, and never settle.

## Many contacts at once: sequential impulses

One contact is easy. In a stack, fixing the contact between the bottom two
boxes disturbs the one above, and so on. Solving them all exactly at once means
solving a system of equations with inequality limits (an LCP). Instead,
**sequential impulses** (Erin Catto, Box2D) solves one contact at a time and
repeats the whole pass several times (8 here). Each pass gets closer: this is
the Gauss–Seidel method.

Two details make it work:

1. **Clamp the running total, not each step.** Keep each contact's total
   impulse so far (`normalImpulse`) and clamp *that* at 0. A later pass can
   then take back part of an earlier pass's overshoot, as long as the total
   still pushes.
2. **Fixed order.** Contacts are visited in sorted pair order every pass, so the
   result is deterministic.

## Warm starting

A box sitting on another needs the same impulse every tick (its weight × dt).
Starting each tick from zero means 8 passes rebuild the whole support every
tick, and in a tall stack they don't get there: the measured result was a 5-box
stack sinking **70 cm in 10 s**.

**Warm starting** remembers last tick's impulse for each contact that persists
(same pair, same normal), applies it first, then iterates from there. The same
stack sank **1.6 mm in 10 s**. Every serious engine does this; it's why engines
keep contacts between frames ("persistent contact manifolds").

## The floor

The floor is a special immovable plane. Objects resting on it (bottom within
0.1 mm) get a floor constraint in the solver: "no downward velocity". It's
solved first in each pass, so the support starts at the bottom of a stack.

## Where it sits in the step

1. Forces: velocity += gravity · dt, damping.
2. Detect: pairs → contacts.
3. **Solve velocities**, warm-started, 8 passes.
4. Move: position += velocity · dt.
5. **Correct positions** (below).
6. Floor lift.

## Position correction

The velocity solve stops objects moving *further* into each other, but overlap
that already exists stays: from the start of a scene (the doorway's rubble),
from rounding, from deep hits. Something must push overlapping objects apart.

Three standard ways:

| Method | How | Problem |
| --- | --- | --- |
| Baumgarte stabilisation | Add a bias to the velocity target: `v_target += β · depth / dt` | The bias is real velocity: objects fly apart, adding energy ("popping") |
| Split impulses | Solve a second, separate "pseudo-velocity" just for position | More code |
| **Projection (ours)** | Move positions directly after the move | Velocities untouched: no energy added |

RubbleSim projects. After moving, each contact's pair is measured again (they
have moved), and

```text
correction = max(depth − slop, 0) × rate          (slop 5 mm, rate 0.4)
a moves −n × correction × (1/m_a) / (1/m_a + 1/m_b)
b moves +n × correction × (1/m_b) / (1/m_a + 1/m_b)
```

- **Shared by inverse mass**, like an impulse: walls and the pusher don't move,
  light objects move more.
- **Slop**: overlap up to 5 mm is allowed. Without it, a resting box would be
  pushed exactly out of contact, fall back under gravity next tick, be pushed
  out again: jitter. With slop, resting contacts stay gently overlapped and
  stable. (Box2D's `linearSlop` is the same 5 mm.)
- **Rate 0.4**: remove 40% of the excess per tick, not all of it. In a pile,
  pushing one pair apart squeezes the next; a full correction overshoots and
  the pile vibrates. 40% per tick still clears a 10 cm overlap in about 15
  ticks (an eighth of a second).
- The floor lift runs after it, so a correction can never leave something in
  the floor.

## How to say it in an interview

- "Collisions are resolved with impulses along the contact normal: J = (target
  − v_rel) / (1/m_a + 1/m_b), clamped so contacts only push. Static and
  kinematic bodies have zero inverse mass."
- "Restitution sets the target separating speed, with a threshold so resting
  contacts don't jitter."
- "Many contacts: sequential impulses (projected Gauss–Seidel), 8 iterations,
  accumulated impulses clamped, fixed order for determinism."
- "Leftover overlap is removed by projecting positions, 40% of the excess over
  a 5 mm slop per step, shared by inverse mass. Unlike Baumgarte it adds no
  velocity, so nothing pops apart."
- "Warm starting from last frame's impulses is what makes stacks stable; I
  measured a 5-box stack sinking 70 cm without it and under 2 mm with it."
