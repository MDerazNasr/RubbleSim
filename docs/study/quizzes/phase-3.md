# Quiz: Phase 3 (collision and physics)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note.

Lessons: [P3.1](../lessons/P3.1-aabb-type.md) ·
[P3.2](../lessons/P3.2-gravity-and-integration.md) ·
[P3.3](../lessons/P3.3-brute-force-pairs.md) ·
[P3.4](../lessons/P3.4-contact-generation.md) ·
[P3.5](../lessons/P3.5-impulse-solver.md) ·
[P3.6](../lessons/P3.6-position-correction.md) ·
[P3.7](../lessons/P3.7-friction.md) ·
[P3.8](../lessons/P3.8-pusher-contacts.md) ·
[P3.9](../lessons/P3.9-sleeping.md) ·
[P3.10](../lessons/P3.10-support-heuristic.md) ·
[P3.11](../lessons/P3.11-spatial-hash-grid.md) ·
[P3.12](../lessons/P3.12-compare-broadphases.md) ·
[P3.13](../lessons/P3.13-contact-records.md) ·
[P3.14](../lessons/P3.14-stability-tests.md) · Concept notes:
[collision-detection.md](../concepts/collision-detection.md),
[integration.md](../concepts/integration.md),
[collision-response.md](../concepts/collision-response.md)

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

## P3.2 Gravity and integration

**Q3.2a** *Interview:* Write one step of semi-implicit Euler and say how it
differs from explicit Euler.

> `v += a·dt; x += v·dt` (velocity first, then position with the new velocity).
> Explicit Euler uses the old velocity: `x += v·dt; v += a·dt`. Same cost, but
> explicit Euler adds energy every step (bounces grow, springs explode), while
> semi-implicit is symplectic and keeps energy bounded.

You:

**Q3.2b** Why doesn't `World::step` use the object's mass for gravity?

> Gravity's force is m·g, and acceleration is force / mass = g. Mass cancels, so
> every object falls the same. Mass matters when objects push each other
> (collisions, via inverse mass).

You:

**Q3.2c** A box falls from rest for 1 s at 120 Hz. True drop 4.905 m; the
simulation gives 4.946 m. Where does the 4 cm come from and how do you shrink it?

> Semi-implicit Euler is first order: it moves each step with the end-of-step
> velocity, overestimating by g·dt·t/2. Halving dt halves the error.

You:

**Q3.2d** Why is damping written `v /= 1 + c·dt` instead of `v -= c·v·dt`?

> Division shrinks towards zero but can never pass it for any c·dt; subtraction
> flips the velocity's direction when c·dt > 1 and becomes unstable. They agree
> for small c·dt.

You:

**Q3.2e** What two corrections does floor contact make, and why only remove the
downward part of the velocity?

> Position: lift the box by the depth it went below the floor. Velocity: set
> v.y to 0 if it was negative. Sideways and upward motion must survive, or
> objects couldn't slide or be thrown up.

You:

**Q3.2f** Why don't kinematic objects get gravity or floor contact?

> They are moved by commands, not forces: the pusher goes exactly where it's
> told. Forces and contacts only act on free bodies; kinematic bodies act like
> infinitely heavy ones.

You:

**Q3.2g** Why are gravity and damping kept in `World` and not in `WorldState`?

> They are setup that never changes during a run, like the timestep. The state
> holds only what changes each tick, so snapshots stay small and it's clear
> what a replay must restore.

You:

**Q3.2h** The first version shifted `bounds` by `depth` after a floor lift, and
a test comparing `bounds` with `aabbFromTransform(transform)` failed. Why, and
what's the rule now?

> Floating-point rounding: `min.y + depth` and `(position.y + depth) - 0.5` can
> differ in the last bit. Now bounds is always recomputed from the transform, so
> it is exactly `aabbFromTransform(transform)` at all times.

You:

## P3.3 Brute-force pairs

**Q3.3a** *Interview:* How many pair checks does an all-pairs broadphase do for
n objects, and what happens when n doubles?

> n(n-1)/2, from an inner loop starting at i + 1. O(n²): doubling n roughly
> quadruples the work.

You:

**Q3.3b** Why keep the slow brute-force version once the spatial hash exists?

> It's simple enough to be obviously correct, so it is the reference: tests run
> both on many scenes and require identical pairs. Any difference is a bug in
> the fast one.

You:

**Q3.3c** Which pairs does `canInteract` reject, and why?

> Pairs where neither object is dynamic: static–static, static–kinematic,
> kinematic–kinematic. Both have infinite mass, so a contact could change
> nothing. Sleeping objects still count so a hit can wake them.

You:

**Q3.3d** Why must pairs come out in a fixed, sorted order?

> The solver applies impulses pair by pair and the result depends on the order.
> A fixed order (sorted by ids) keeps runs deterministic; a hash map's iteration
> order must never decide it.

You:

**Q3.3e** What does `auto operator<=>(const ObjectPair &) const = default;`
give you?

> Compiler-written comparisons member by member (first, then second): `<`,
> `>`, `<=`, `>=`, and with a defaulted `<=>` also `==` and `!=`. Enables
> sorting, `std::is_sorted` and comparing vectors of pairs in tests.

You:

## P3.4 Contact generation

**Q3.4a** *Interview:* What three things does a contact hold, and what is each
used for?

> The normal (direction to push them apart), the penetration depth (how far)
> and the contact point (where; for records, debug drawing and, with rotation,
> torque).

You:

**Q3.4b** How does RubbleSim choose the normal for two overlapping boxes?

> On each axis, compute how far the second box must move up (a.max - b.min) or
> down (b.max - a.min) to clear the first; take the smaller as that axis's
> depth. The axis with the smallest depth is the normal, pointing the shorter
> way. This is the minimum translation vector.

You:

**Q3.4c** Why is the overlap region's width the wrong depth? Give an example.

> If one box spans the other on an axis, the region is the smaller box's whole
> width, but escaping needs more: a box from x 1.25 to 1.75 inside one from -2
> to 2 has a 0.5-wide region but must move 0.75. Pushing by 0.5 leaves them
> overlapping, so the pile never settles.

You:

**Q3.4d** Which way does the normal point, and why must that be fixed once?

> From first towards second: the solver pushes second along +normal and first
> along -normal. If the generator and solver disagreed, objects would be pulled
> together instead of apart.

You:

**Q3.4e** Two identical boxes sit in exactly the same place. What contact do
you get, and why does it matter that it's always that one?

> Normal +x, depth 1: equal depths keep the first axis (strict <) and equal
> centres choose +. A fixed tie rule keeps runs deterministic, which replays
> depend on.

You:

**Q3.4f** *Interview:* When does "push out along the smallest overlap" give the
wrong answer, and what can you do?

> When an object moved so far in one step that it went more than halfway
> through: it gets pushed out the far side (tunnelling). Fixes: smaller steps,
> speed caps (RubbleSim's choice), continuous collision detection.

You:

**Q3.4g** Why does `makeContact` return `std::optional<Contact>`?

> "No contact" is a normal result (boxes moved apart since the broadphase).
> The optional makes the caller handle it; no sentinel like depth -1 to forget
> about.

You:

**Q3.4h** The hand-written tests all passed with the bug. What found it?

> A randomized property test: for 500 random pairs, pushing the second box out
> by the depth along the normal must leave them exactly touching. Random cases
> included containment, which the hand-picked examples didn't.

You:

## P3.5 Impulse solver

**Q3.5a** *Interview:* Derive the impulse for one contact.

> Relative normal velocity v_rel = (v_b − v_a)·n. An impulse J along n changes
> v_b by J/m_b and v_a by −J/m_a, so v_rel changes by J(1/m_a + 1/m_b). To reach
> the target: J = (v_target − v_rel) / (1/m_a + 1/m_b).

You:

**Q3.5b** A 10 kg crate at 1 m/s hits a 1 kg box at rest, no bounce. Final
speeds and impulse?

> Both 10/11 ≈ 0.909 m/s (momentum 10 shared by 11 kg). Impulse on the box =
> 1 kg × 0.909 m/s ≈ 0.909 N·s.

You:

**Q3.5c** How do walls and the pusher stay put without special-case code?

> Their inverse mass is 0, so impulses change their velocity by nothing and
> the other object takes the whole correction.

You:

**Q3.5d** Why is there a restitution threshold?

> Gravity gives resting objects a small downward speed every tick. With bounce
> applied to that, they would hop forever. Below 1 m/s closing speed the target
> is 0, so they settle.

You:

**Q3.5e** *Interview:* Why clamp the accumulated impulse instead of each
iteration's impulse?

> Gauss–Seidel can overshoot in an early pass. Clamping the total lets later
> passes take some back (negative increments) while the contact overall only
> pushes. Clamping each increment would lock in the overshoot and cause jitter.

You:

**Q3.5f** *Interview:* What is warm starting and what did it change here?

> Starting each contact from last step's impulse (same pair, same normal)
> instead of 0. A 5-box stack sank 702 mm in 10 s without it and 1.6 mm with
> it at 8 iterations.

You:

**Q3.5g** Why is the bounce target computed before the iterations?

> It must come from the speed at impact. Inside the loop, later passes would
> see the already-reduced speed and bounce less (or not at all).

You:

**Q3.5h** Why are last step's contacts part of `WorldState`?

> Warm starting reads them, so they affect the next step. A snapshot without
> them would restore a world that steps differently from the original, which
> breaks replays.

You:

## P3.6 Position correction

**Q3.6a** Why can't the velocity solver remove an overlap that already exists?

> It only makes the relative velocity along the normal ≥ 0: objects stop moving
> further in, but nothing moves them back out.

You:

**Q3.6b** *Interview:* Compare Baumgarte stabilisation with position
projection.

> Baumgarte adds β·depth/dt to the velocity target: simple, but that velocity is
> real, so objects pop apart and gain energy. Projection moves positions
> directly after the step and leaves velocities alone, so no energy is added.

You:

**Q3.6c** What is the slop for?

> Allowed overlap (5 mm). Resting contacts stay slightly overlapped and remain
> contacts. Without it they'd be pushed exactly apart, fall back, be pushed
> again: jitter.

You:

**Q3.6d** Why correct only 40% of the excess per step?

> In piles, separating one pair squeezes others; full correction overshoots and
> the pile vibrates. 40% converges smoothly and still clears 30 cm in about 20
> ticks.

You:

**Q3.6e** Why measure each pair again before correcting it?

> The contacts were found before the move, and earlier corrections in the pass
> move objects too. The current overlap is what needs fixing.

You:

## P3.7 Friction

**Q3.7a** *Interview:* State Coulomb's friction law and how it becomes an
impulse in a solver.

> Friction ≤ μ × normal force. In the solver: compute the tangential impulse
> that would stop all sliding, add it to the running total, and cut the total to
> length μ × the contact's normal impulse.

You:

**Q3.7b** A crate slides at 2 m/s with μ = 0.5. How far does it go, and does
its mass matter?

> v²/(2μg) = 4 / 9.81 ≈ 0.41 m. Mass doesn't matter: friction μmg gives
> deceleration μg.

You:

**Q3.7c** How can you test friction without a sloped floor?

> Tilt gravity instead. At 20° (tan = 0.36) a crate with μ = 0.5 holds; with
> μ = 0.2 it accelerates at g(sin θ − μ cos θ).

You:

**Q3.7d** Friction circle or friction box: what's the difference?

> Circle: clamp the tangential impulse vector's length (same resistance in
> every direction). Box: clamp each tangent direction separately; cheaper, but
> diagonal sliding gets up to √2 more friction allowance.

You:

**Q3.7e** Why is friction solved before the normal impulse in each pass?

> Friction needs the normal impulse for its limit, and the normal constraint
> (don't sink in) matters more, so it gets the last word in each pass.

You:

## P3.8 Pusher contacts

**Q3.8a** *Interview:* What is a kinematic body, and what happens when two
immovable bodies meet in an impulse solver?

> A body moved by commands, acting as infinite mass (inverse mass 0): contacts
> don't change it. Two of them meeting give 1/m_a + 1/m_b = 0, so there's no
> impulse to compute; the pair is skipped and game logic must decide.

You:

**Q3.8b** How does the pusher slide along a wall instead of stopping dead?

> Only the velocity component into the wall is removed: v −= n(v·n) when
> v·n > 0. The component along the wall remains.

You:

**Q3.8c** How does the pusher know a crate in front is pinned against a wall?

> Breadth-first search over the contact graph from the crate, following only
> contacts in the push direction; reaching a static object means blocked. Each
> object is visited once, so a row of crates against a wall works too.

You:

**Q3.8d** Why both limit the pusher's velocity and back it out of walls?

> It only detects a wall once it overlaps it, so it can end a step up to one
> step's travel inside. Limiting velocity stops it going further; backing out
> removes the overlap that already happened.

You:

**Q3.8e** Why block instead of modelling a motor force limit?

> A force limit needs the solver's impulses first and then a re-solve, and a
> tuned limit. Blocking gives the same visible behaviour in RubbleSim's scenes,
> deterministically and cheaply; a force limit can come later if needed.

You:

## P3.9 Sleeping

**Q3.9a** *Interview:* What is sleeping in a physics engine and why do engines
do it?

> Objects that have stayed nearly still for a while are skipped: no forces,
> no solving, no moving. A settled pile then costs almost nothing, and it
> can't drift or jitter, because nothing changes it.

You:

**Q3.9b** What are RubbleSim's rules for falling asleep and waking up?

> Asleep after 0.5 s below 0.05 m/s (velocity then set to 0). Woken by a
> contact with an awake, non-static object faster than 0.05 m/s (a crate or
> the pusher), or by losing support: no floor and no contact below it.

You:

**Q3.9c** Why does the object need to be slow for half a second, not just one
step?

> A thrown or bouncing object is momentarily still at the top of its arc or
> the moment it turns round. Requiring a stretch of stillness only sleeps
> objects that have really settled.

You:

**Q3.9d** Contacts are now found before gravity is added. Why?

> Wake checks look at neighbours' speeds. After gravity every resting object
> has a downward speed of 0.08 m/s for a moment, above the limit, so a box
> resting on a sleeper would wake it every step. Before gravity its speed is
> the settled one, about 0.

You:

**Q3.9e** *Interview:* What goes wrong with sleeping, and how do big engines
handle it?

> A slow but real motion can be frozen (a crate creeping at 0.04 m/s stops).
> A sleeper can be left floating if its support disappears without touching
> it, hence the support check. Box2D, PhysX and Bullet sleep whole islands
> (groups of touching objects) together, so a pile sleeps and wakes as one;
> RubbleSim sleeps objects one by one, and waking spreads through contacts a
> step at a time.

You:

## P3.10 Support heuristic

**Q3.10a** Why does RubbleSim need a support heuristic at all?

> Objects don't rotate. A box whose centre hangs past an edge would tip off
> in reality, but without rotation nothing makes it fall: it balances forever.

You:

**Q3.10b** *Interview:* When is a resting body stable, physically?

> When its centre of mass is above its support polygon: the convex outline
> around all its contact points with what's under it. Otherwise gravity makes
> a turning moment about the edge and it tips.

You:

**Q3.10c** How does RubbleSim approximate the support polygon, and when is
that wrong?

> The rectangle around the footprint overlaps with every object under it.
> For axis-aligned boxes this is close; for rotated objects or supports in an
> L shape the rectangle is bigger than the true outline, so some boxes are
> called supported when they would tip. It also checks each box only against
> what's directly under it, not a whole tower's combined centre.

You:

**Q3.10d** Why does the nudge move the position instead of adding velocity?

> Friction with the support would cancel a small added velocity every step
> (it can resist up to μg), and a slow box would fall asleep on the edge. A
> fixed sideways move each step (0.5 m/s) always gets it off, and it is kept
> awake while it happens.

You:

**Q3.10e** What happens when a tipping box has a neighbour on that side?

> It isn't moved into it: the part of the nudge towards a side contact is
> removed, so it leans on the neighbour. Without that it was pushed 15 mm
> into a neighbour in the doorway scene.

You:

**Q3.10f** *Interview:* How would a full engine handle this instead?

> With rotation: angular velocity, an inertia tensor and contact points at
> the corners. The contact impulses then make a turning moment and the box
> tips on its own. RubbleSim leaves rotation out of V1 (the plan's physics
> section: no angular velocity in V1).
>
> Since Phase 4, MuJoCo does exactly this for scenes that choose it (D38).

You:

## P3.11 Spatial hash grid

**Q3.11a** *Interview:* Explain how a spatial hash broadphase works and why
it's faster than checking every pair.

> Space is cut into equal cells; each object is listed in every cell its
> bounds touch. Only objects sharing a cell can overlap, so only those are
> compared (with the exact AABB test). With objects about cell-sized each cell
> holds a few objects, so the work grows about with n instead of n².

You:

**Q3.11b** A from x = 0.2 to 1.0, B from x = 1.0 to 1.7, 1 m cells, same y and
z. Which cells, compared, paired?

> A: cells 0 and 1 (floor(1.0) = 1). B: cell 1. They share cell 1, so they're
> compared, and paired because touching counts.

You:

**Q3.11c** Why `floor(x / s)` and not a cast to int?

> A cast rounds towards zero: −0.5 and +0.5 both go to cell 0, which becomes
> twice as wide. Not wrong (nothing is missed) but slower around the origin.

You:

**Q3.11d** How does RubbleSim find the objects in each cell without a hash
table, and why?

> It packs each cell's coordinates into a 64-bit key, makes (key, id) entries
> and sorts them: each cell's objects become a run. Deterministic (no memory
> addresses involved), cache-friendly, no per-cell allocation, no collisions.

You:

**Q3.11e** Why can the same pair be found more than once, and how is it
handled?

> Two objects can share several cells and are compared in each. The pairs are
> sorted (needed anyway for the solver's fixed order) and std::unique drops the
> repeats. Alternative: only report a pair in the cell holding the min corner of
> their overlap.

You:

**Q3.11f** What would go wrong if two different cells could share a key, and
how do table-based grids deal with it?

> Extra comparisons, and one object can appear twice in a bucket, giving a
> self-pair. Table-based versions skip a == b. RubbleSim's packed keys can't
> collide.

You:

**Q3.11g** Why is the floor kept out of the grid, and how is it still found?

> It would be listed in every floor-level cell and compared with everything in
> them. Objects covering more than 64 cells are kept out and checked against
> every object directly: a few objects × n checks is cheap.

You:

**Q3.11h** *Interview:* How do you choose the cell size, and when is a grid the
wrong choice?

> About the typical object size. Too small: many entries per object. Too big:
> many objects per cell. Wrong for very mixed sizes or dense clumps (use a
> hierarchical grid or a dynamic AABB tree); sweep and prune suits scenes where
> little moves.

You:

**Q3.11i** Why is the grid a member of World but not of WorldState?

> It's scratch space reused for speed. The result of a step doesn't depend on
> what it held, so snapshots and replays don't need it.

You:

## P3.12 Compare broadphases

**Q3.12a** *Interview:* How do you test an optimised algorithm when you can't
work out the right answer by hand for big inputs?

> Differential testing: run it against a simple, obviously correct reference
> (here the brute force) on many generated inputs and require identical
> results. The reference only needs to be trustworthy, not fast.

You:

**Q3.12b** Why random scenes *and* hand-picked edge cases *and* simulated
scenes?

> Random scenes cover combinations nobody would think of. Edge cases (boxes
> exactly on cell edges, touching) hit the spots where rounding bugs live,
> which random floats rarely land on. Simulated scenes have the real
> distribution: resting contacts, piles, sleepers, the floor and walls.

You:

**Q3.12c** Why seeded randomness rather than truly random tests?

> A failure must be reproducible: the seed is printed with the failure, and
> rerunning with it gives the same scene. Unseeded random tests fail once and
> can't be debugged.

You:

**Q3.12d** What does the failure message show, and why bother?

> The missing and extra pairs (set differences), plus the seed and cell size.
> That points straight at the objects to look at instead of "vectors differ".

You:

**Q3.12e** The grid matched on all 8,000 scene × cell-size combinations. Does
that prove it correct?

> No: testing shows the presence of bugs, not their absence. It gives strong
> evidence across many shapes of input, and the argument for correctness
> (sharing a point means sharing a cell, and every candidate gets the exact
> test) covers the rest.

You:

## P3.13 Contact records

**Q3.13a** What does a contact record hold, and what is each part for?

> Tick (when), the pair (who), point (where), normal (which way they push
> apart), relative velocity before solving (how they were moving), and
> strength (how hard: the accumulated normal impulse). Used by the debug view,
> exports, heatmaps and metrics.

You:

**Q3.13b** *Interview:* Why use the solver's normal impulse as "contact
strength"?

> It's what the physics actually applied: for a hit about mass × speed change,
> for resting contact weight × dt. It's already computed, includes everything
> pushing through a stack, and has physical units (N·s).

You:

**Q3.13c** A 20 kg crate is hit at 2 m/s by the pusher (infinite mass) with
restitution 0.1. What strength do you expect?

> 20 × 2 × (1 + 0.1) = 44 N·s. Measured 44.8 (gravity and friction add a
> little).

You:

**Q3.13d** Why is the relative velocity taken before the solve?

> After the solve the pair is no longer closing (that's the solver's job), so
> the impact speed would be lost. Before, it shows how fast they came together.

You:

**Q3.13e** Two crates resting on each other fall asleep. What strength does
their record show, and why?

> Still about the top crate's weight × dt: the pair isn't solved while asleep,
> but the impulse carried over from the last step stays on the contact. It
> still presses with that weight.

You:

**Q3.13f** How would you turn a strength into a force, and why might you?

> Divide by the timestep: force ≈ impulse / dt. Impulses depend on dt (half
> the step, half the resting impulse); forces don't, so forces compare across
> different step rates.

You:

## P3.14 Stability tests

**Q3.14a** How do you turn "a stack stands still" into a test?

> Give it numbers: after a settling second, no object faster than 0.01 m/s,
> zero sideways drift, sinking no more than the slop per contact, and all
> asleep at the end of 10 s.

You:

**Q3.14b** Why check "inside the arena" every tick instead of at the end?

> It's an invariant: it must hold at every moment. An object could tunnel out
> and fall back, or be outside for a while, and an end-only check would miss
> it. Checking every tick also reports exactly when it broke.

You:

**Q3.14c** *Interview:* Why do sequential-impulse solvers struggle with large
mass ratios, and what can you do?

> Each contact is solved alone, so a heavy body's weight needs many passes to
> reach the ground through light bodies; with a fixed iteration count the
> stack sinks and jitters. Keep ratios under ~10:1, add iterations, solve
> bottom-up (shock propagation), or use a direct or block solver.

You:

**Q3.14d** Why does a tower of 1 m crates ride along when its base is pushed,
while 0.6 m crates fall?

> The bottom crate gets ahead of the next by v²/(2μg) = 0.41 m before
> friction drags it along. A crate only falls (support heuristic) when its
> centre is past the edge: past 0.3 m for 0.6 m crates, but never past 0.5 m
> for 1 m crates. Without rotation nothing makes the tall tower tip.

You:

**Q3.14e** What is settling time and what did RubbleSim measure?

> From the pusher stopping until every loose object is asleep and stays
> asleep. 0.58 to 1.04 s over 10 doorway layouts; the test allows 5 s.

You:

