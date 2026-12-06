# Rotation, rolling and MuJoCo

Used in: P4.1 (trial) and all of Phase 4. Builds on
[integration.md](integration.md) and
[collision-response.md](collision-response.md).

Phase 3's objects could only **move** (position and velocity). Real objects
also **turn**. That is what lets a ball roll, a pipe roll one way but slide
the other, and a tower tip over. This note explains rotation from first
principles, then MuJoCo, the engine RubbleSim uses for it.

## 1. What a body needs to turn

A body that only moves needs: position, velocity, mass. To turn it also needs
three more things:

| Moving | Turning | Meaning |
| --- | --- | --- |
| position | **orientation** | which way it faces |
| velocity (m/s) | **angular velocity** (rad/s) | how fast it spins, around which axis |
| mass (kg) | **inertia** (kg·m²) | how hard it is to start or stop spinning |
| force (N) | **torque** (N·m) | a twist: a force applied off-centre |

**Torque.** Push a box through its centre and it slides. Push it near the top
edge and it also starts turning. Torque = r × F, where r runs from the centre
of mass to where the force acts. A contact force at a box's corner makes
torque; that is how a pushed tower starts to tip **without any special rule**.
Phase 3's support heuristic (P3.10) was a stand-in for exactly this.

## 2. Orientation as a quaternion

Three angles (roll, pitch, yaw, called Euler angles) are easy to read but have
**gimbal lock**: at some orientations two of the angles turn the body the same
way, so one way of turning is lost, and blending between orientations goes
wrong. Physics engines store orientation as a **quaternion**: four numbers
(w, x, y, z) with length 1. A turn by angle θ around a unit axis a is
`(cos θ/2, a·sin θ/2)`.

Why engines like them: no gimbal lock, cheap to combine (multiply two), cheap
to keep valid (rescale to length 1), and each step's spin is added as
`q += ½ · (0, ω) · q · dt`, then normalised. RubbleSim's scenario files keep
degrees for people; the world state stores the quaternion (P4.4).

### Quaternions in practice (P4.4)

- **Combining turns.** `q2 * q1` means "turn by q1, then by q2": like
  matrices, products act right to left. RubbleSim's angles from scenario files
  become `qz * qy * qx`: X first, then Y, then Z, matching the old matrix
  order exactly.
- **Turning a vector.** `q * v` (GLM) turns the vector v; underneath it is
  `q v q⁻¹`. RubbleSim uses it to find where the pusher's front points.
- **To a matrix.** `glm::mat4_cast(q)` gives the 3×3 rotation inside a 4×4
  matrix, which the model matrix uses: `T * R * S`.
- **Two quaternions per turn.** q and −q describe the same turn (each number
  negated). Compare turns by what they do to vectors, not by their four
  numbers.
- **Angular velocity is a vector,** not a quaternion: its direction is the
  axis (right-hand rule: curl your right hand's fingers the way it turns,
  your thumb points along the vector) and its length the rate in rad/s. An
  object spinning at 2 rad/s about the vertical has angular velocity
  (0, 2, 0).



Inertia depends on **how the mass is spread**, not just how much. Mass far from
the axis is harder to spin.

| Shape | Inertia about its centre |
| --- | --- |
| Solid ball | 2/5 · m · r² |
| Hollow ball (a soccer ball) | 2/3 · m · r² |
| Box with sides a, b (about the third axis) | 1/12 · m · (a² + b²) |
| Solid cylinder, about its long axis | 1/2 · m · r² |

For shapes that aren't spheres it's a 3×3 matrix (the **inertia tensor**),
because a pipe spins easily about its long axis and hard end over end. MuJoCo
computes it from the shape and the density, so a lead pipe and a plastic pipe
of the same size behave differently without extra work.

**Density and volume (P4.5).** Mass = density × volume, with density in kg per
cubic metre: water 1,000, wood about 500, steel 7,850, lead 11,340. Volumes:
box x·y·z, cylinder πr²h, sphere 4/3·πr³, capsule πr²·(straight part) plus
one whole ball. This assumes the object is **solid**. A football or a pipe is
hollow: far lighter than its volume suggests, and its mass sits at the
outside, so it is harder to spin (the hollow-ball row above). For those, give
the mass directly and tell the engine the mass is a shell.

## 4. Rolling versus sliding

A ball **rolls without slipping** when its contact point isn't sliding:
`v = ω · r`. Throw a ball along the floor without spin: friction at the contact
slows the sliding and spins the ball up until it rolls. Conservation of
angular momentum about the contact point gives the final speed:

```text
v_final = v_start / (1 + I / (m r²))
  solid ball:  v_start · 5/7
  hollow ball: v_start · 3/5
```

The P4.1 trial launched a hollow ball at 2.00 m/s: it ended rolling at
**1.20 m/s** = 2 × 3/5. A check of the engine against a textbook result.

**Why a real ball stops.** Perfect rolling loses no energy, so in a simulation
a ball rolls forever (the trial's ball without rolling friction travelled 12 m
in 10 s at constant speed). Real balls and floors squash a little, which
resists rolling. Engines model it as **rolling friction**: a torque against
the spin of at most μ_roll × normal force, where μ_roll is a length (metres).
In the trial, a ball launched at 2 m/s had slowed to 0.46 m/s after 10 s
and 8 m with μ_roll = 0.002 m, and stopped within 1 m with 0.02 m.

**Rolling friction slows a ball steadily (P4.10).** The torque μ_roll × N
against the spin slows a rolling ball at a constant rate
`a = μ_roll · g / (r · (1 + I/(m r²)))` (solid ball: 1 + 2/5), so its speed
falls in a straight line and it rolls `v² / (2a)`. MuJoCo matched the rate
to within 4% (a bit slower, because its contacts are slightly soft) and
creeps for a fraction of a second at the very end.

**Pipes.** A pipe lying across the push rolls (trial: spun at 32 rad/s and
travelled 5.3 m). Lying along the push it can't roll that way, so it slides
and stops as soon as the blade does (1.8 m).

## 5. MuJoCo

**MuJoCo** (Multi-Joint dynamics with Contact) is an open-source physics engine
from Google DeepMind, written in C, standard in robotics research and robot
learning. Three ideas matter here:

**Spec, model, data.**

- `mjSpec`: an editable description of the scene (bodies, shapes, joints,
  options). Built in code or parsed from an MJCF XML file. RubbleSim builds it
  from its own JSON scenarios, so there are no MJCF files to write.
- `mjModel`: the compiled, **read-only** scene: sizes, masses, inertias.
- `mjData`: **everything that changes**: positions (`qpos`), velocities
  (`qvel`), contacts, forces. `mj_step(model, data)` advances it one step.

The split is the same idea as RubbleSim's `WorldState` (P2.2): copy `mjData`
and you have a complete snapshot, which is what replay and scrubbing need.

**Bodies and joints.** A body only moves if a joint lets it. A **free joint**
gives all six ways to move (3 sliding, 3 turning): right for loose rubble. A
body with no joint is welded to its parent (walls, floor).

**Mocap bodies.** A body marked `mocap` is moved by setting its position each
step; contacts never push it. It counts as fixed to the world, so MuJoCo
makes no contacts between it and the walls: a mocap blade drives straight
through them. Joining a real body to the mocap body with a spring-like
**weld** fixes that, but the weld's damping holds the body back (it reached
1.7 of 2 m/s in a trial).

**Actuators (motors).** What RubbleSim uses for the pusher (P4.7). The blade
is a real body with three joints (slide x, slide y, turn about z), and each
joint has an actuator:

- a **velocity servo** on each slide: force = gain × (commanded − actual
  speed), so it settles at exactly the commanded speed;
- a **position servo** on the turn: torque = stiffness × (target − angle) −
  damping × spin, critically damped so it doesn't overshoot;
- a **force limit** on all three, so a wall or a pinned crate *stalls* the
  motor instead of being driven through. That is how a real robot behaves.

**Step size and integrators.** MuJoCo's default step is 2 ms (500 a second).
RubbleSim ticks at 120 a second and lets MuJoCo take **4 substeps** per tick
(480 a second): at 120, objects squeezed between the blade and a wall were
thrown over it. The integrator is **implicitfast**, MuJoCo's recommendation:
it treats speed-dependent forces (the motors' damping) implicitly, which kept
a thin heavy pipe from blowing up.

**Reading results.** `qpos`/`qvel` are the joints' own numbers and are up to
date after `mj_step`. `xpos`/`xquat` (world poses) are computed at the
*start* of the step, so they lag one step behind. A free joint's 6 velocities
are 3 linear in world axes and 3 angular in the **body's own axes**; turn the
angular part by the body's rotation to get world axes.

**Soft (compliant) contacts.** Phase 3's solver treated contacts as hard:
impulses stop all interpenetration, and a slop absorbs the rest. MuJoCo
treats each contact as **slightly soft**: a stiff spring and damper that
allows a tiny overlap, and solves all contacts together as one optimisation
problem rather than one at a time. Two settings per contact, `solref`
(stiffness and damping, as a time constant and damping ratio) and `solimp`
(how the softness changes with depth), let you make rubber softer than steel.
This "compliant contact" model is a big reason robotics uses MuJoCo: it is
smooth and stable, which matters for control and learning.

**Contact dimensions (`condim`).** How much friction a contact has:
1 = none, 3 = sliding (the usual), 4 = plus twisting, 6 = plus rolling.
A geom's friction is three numbers: **sliding, twisting, rolling**.

**Sleeping.** With `mjENBL_SLEEP`, bodies that stay slow are taken out of the
solve, like Phase 3's P3.9. In the trial a settled 250-object heap cost
18 ms per step awake and 0.02 ms asleep. MuJoCo also stops *checking
contacts* between sleeping bodies (a settled stack reports none) and puts
bodies to sleep after a fraction of a second; `data->body_awake[body]` says
which are asleep.

**Contacts in `mjData` (P4.8).** After `mj_step`, `data->contact[0..ncon)`
holds every contact point found: `geom[2]` (which two shapes), `pos` (the
point, midway between them), `dist` (negative = overlap), `frame` (row 1 is
the normal, from geom[0] to geom[1]; rows 2 and 3 the friction directions)
and `exclude` (non-zero = found but not solved). A box on a box gives
**four points**, one per corner. `mj_contactForce` gives a point's force in
its frame: the push along the normal, then the two friction forces.
RubbleSim turns them into one `Contact` per pair per tick: force × time =
impulse, summed over the points and the 4 substeps, at the push-weighted
average point.

### Building a model in code (P4.6)

**Changing axes.** RubbleSim has y up; MuJoCo has z up. Both are
right-handed, so going from one to the other is a **quarter turn about x**:
our (x, y, z) is MuJoCo's (x, −z, y). The minus sign matters: swapping y and
z without it is a *mirror*, which turns right hands into left hands and makes
every rotation spin the wrong way. A quaternion converts the same way as a
vector, because its (x, y, z) part is its turning axis: (w, x, y, z) becomes
(w, x, −z, y).

**Size conventions.** RubbleSim gives full sizes; MuJoCo gives half-sizes for
a box, the radius for a sphere, and radius plus half-length for cylinders and
capsules, where a capsule's half-length leaves out its rounded ends. Both put
a cylinder's axis along the shape's own "up" (our y, MuJoCo's z), so after the
axis change no extra turn is needed.

**How two materials combine.** When two geoms touch, MuJoCo needs one
friction for the contact. By default it takes the **larger** of the two (and
averages the contact springs). A geom with a higher `priority` wins outright.
RubbleSim gives free objects priority 1 and the ground, walls and pusher 0,
so against the scenery an object's own material decides.

**Why MuJoCo's contacts don't bounce here.** A MuJoCo contact is a stiff
spring with a damper (time constant 0.02 s, damping ratio 1 by default:
*critically damped*, no bounce). Lowering the damping ratio should make it
bounce, but a spring stepped too coarsely gains energy instead of losing it.
At RubbleSim's 120 steps a second, the damping ratios for a restitution of
0.5 and above made a ball come back *faster* than it fell: 50 times faster at
0.9 (P4.6 lesson). MuJoCo's own
default step is 2 ms (500 a second) for this reason. So RubbleSim keeps the
default, stable contact, and bounciness stays a box-engine setting.

## 6. How to say it in an interview

- **Robotics and simulation:** "My main engine is MuJoCo: free bodies for the
  debris, a motor-driven body for the robot's blade, soft contacts with rolling
  friction. I build the model in code from my scenario files with `mjSpec`, and
  copy `mjData` for snapshots. I checked it against textbook results, like a
  hollow ball settling into rolling at 3/5 of its launch speed."
- **Game engines:** "Rotation needs orientation as a quaternion, angular
  velocity and an inertia tensor; contacts at corners create torque, so things
  tip on their own. I first wrote a box-only sequential-impulse solver, then
  compared it to MuJoCo on the same scenes."
- **C++ and systems:** "MuJoCo is a C library with a clean split between
  read-only model and mutable data. I wrap it behind a `PhysicsBackend`
  interface so the rest of the program, the debug views, replay and exports,
  never depend on which engine runs."
