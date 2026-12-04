# Integration: moving objects under forces

Used in: P3.2 (gravity), P3.5 onwards (impulses change velocity), every tick.
Builds on [simulation-loop.md](simulation-loop.md).

## The problem

Physics tells us how things **change**: gravity changes velocity by 9.81 m/s
every second; velocity changes position. A simulation has to turn "how fast
things change" into "where things are next tick". Doing that in small steps is
called **numerical integration**. ("Integrating" is the maths word for adding
up many small changes.)

## Three quantities

| Quantity | Meaning | Units |
| --- | --- | --- |
| position `x` | where it is | m |
| velocity `v` | how fast position changes | m/s |
| acceleration `a` | how fast velocity changes | m/s² |

Gravity is an acceleration: `a = (0, -9.81, 0)`. Newton's second law says force
= mass × acceleration, so gravity's force is `m g`, and the acceleration it causes
is `m g / m = g`: the same for every mass. That's why a feather and a hammer fall
together on the Moon, and why `World::step` never looks at mass for gravity.

## Euler's methods

Over one small timestep `dt`, assume things change at a steady rate:

**Explicit (forward) Euler**: use the values from the start of the step.

```text
x(next) = x + v · dt
v(next) = v + a · dt
```

**Semi-implicit (symplectic) Euler**: update velocity first, then move with the
**new** velocity.

```text
v(next) = v + a · dt
x(next) = x + v(next) · dt
```

The only difference is the order of two lines, but it matters a lot:

- Explicit Euler **adds energy** every step. A bouncing ball bounces higher each
  time, a spring oscillates wider and wider, an orbit spirals out. Errors grow
  until things explode.
- Semi-implicit Euler keeps energy almost constant over time for springs and
  orbits (it is **symplectic**: it keeps the shape of the motion, with small
  wobbles that don't grow). It costs exactly the same.

Almost every game and robotics physics engine (Box2D, Bullet, PhysX, MuJoCo's
default) uses semi-implicit Euler for this reason.

### How accurate is it?

From rest, after n steps: `v = -g n dt`, exactly the true speed. Position has
dropped `g dt² (1 + 2 + … + n) = g dt² n(n+1)/2`, while the true drop is
`g (n dt)² / 2`. The difference is `g dt · t / 2`: after 1 s at 120 Hz, 4.1 cm
too far (4.946 m instead of 4.905 m). The error shrinks in proportion to `dt`
(**first-order** accuracy). That is plenty for a game or a robot planner; it
would not be for a satellite.

Higher-order methods (Verlet, Runge-Kutta 4) are more accurate per step but
need more work per step and don't cope well with sudden velocity changes from
collisions. Fixed small steps plus semi-implicit Euler is the standard trade.

## Damping

Real objects lose energy to air and to friction. A simple model: velocity
shrinks a little every step. RubbleSim uses a rate `c` per second:

```text
v(next) = v / (1 + c · dt)
```

- `c = 0`: no change.
- Dividing (instead of subtracting `c · v · dt`) can never flip the velocity's
  direction, however large `c · dt` is. Subtracting would overshoot past zero
  if `c · dt > 1`. Box2D uses the same form.
- Over one second it approaches the exact exponential decay `e^(-c)`.

Damping also helps stability: small numerical wobbles die out instead of
lingering. Too much makes things look like they move through syrup.

## Floor contact (the simplest collision)

After moving, any free object whose bounding box dipped below the floor is
lifted back so its bottom is on the floor, and if it was moving down its
vertical speed is set to 0. This is a **position correction** plus a **velocity
correction**: the same two jobs the full contact solver does later (P3.5,
P3.6), here only for one flat plane.

At rest, every tick gravity pulls the box down by `g dt²` (0.7 mm) and the floor
puts it straight back: the stored position comes back exactly to the same
number, so a resting box doesn't jitter.

## Order inside one RubbleSim step

1. Pusher: velocity from the command.
2. Free objects: velocity += gravity · dt, then damping.
3. Every non-static, awake object: position += velocity · dt; bounds updated.
4. Free objects: floor contact.

Later tasks put collision detection and the contact solver between 2 and 3.

## How to say it in an interview

- "I use semi-implicit Euler: update velocity from forces, then position from
  the new velocity. Same cost as explicit Euler, but it doesn't pump energy into
  the system, so stacks and bounces stay stable. It's what Box2D and Bullet do."
- "It's first order: the position error over time t is about g dt t / 2, so a
  fixed 120 Hz step is accurate to a few centimetres per second of free fall."
- "Damping is v / (1 + c dt): it can't overshoot zero for any rate."
- "Gravity is an acceleration, so mass cancels; mass matters for collisions,
  through inverse mass."
