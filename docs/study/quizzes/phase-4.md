# Quiz: Phase 4 (MuJoCo backend)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note.

Lessons: [P4.1](../lessons/P4.1-mujoco-trial.md) ·
[P4.2](../lessons/P4.2-fetch-mujoco.md) ·
[P4.3](../lessons/P4.3-physics-backend.md) · Concept notes:
[rotation-and-mujoco](../concepts/rotation-and-mujoco.md),
[interfaces-and-ownership](../concepts/interfaces-and-ownership.md)

## P4.1 MuJoCo trial

**Q4.1a** What four quantities does a body need to turn, beside the ones it
needs to move?

> Orientation (which way it faces), angular velocity (how fast it spins and
> around which axis), inertia (how hard it is to spin) and torque (the twist
> that changes the spin; a force applied off-centre).

You:

**Q4.1b** *Interview:* Why do physics engines store orientation as a
quaternion rather than three angles?

> Three angles (Euler angles) suffer gimbal lock: at some orientations two
> angles turn the body the same way and a direction of turning is lost, and
> blending orientations goes wrong. Quaternions have no gimbal lock, combine by
> multiplication, and stay valid by rescaling to length 1.

You:

**Q4.1c** A hollow ball is launched along the floor at 2 m/s with no spin.
What speed does it end up rolling at, and why?

> 2 × 3/5 = 1.2 m/s. Friction converts sliding into spin until v = ωr;
> angular momentum about the contact point is conserved, giving
> v_start / (1 + I/(m r²)) with I = 2/3 m r² for a hollow sphere. The trial
> measured 1.20 m/s.

You:

**Q4.1d** Why does a simulated ball roll forever unless you add rolling
friction, and what is rolling friction physically?

> Rolling without slipping loses no energy in a rigid-body model. Real balls
> and floors deform slightly, which resists rolling. Engines model it as a
> torque against the spin, at most μ_roll × normal force, with μ_roll a length.

You:

**Q4.1e** Name MuJoCo's three main data structures and what each holds.

> mjSpec: the editable scene description (built in code or from XML).
> mjModel: the compiled, read-only scene (sizes, masses, inertias).
> mjData: everything that changes (positions, velocities, contacts, forces).
> Copying mjData gives a complete snapshot.

You:

**Q4.1f** *Interview:* What is a mocap body, and why is it a good fit for a
robot's blade?

> A body moved by setting its position each step; contacts never push it. It
> behaves like a kinematic body with infinite mass, which is how RubbleSim's
> pusher works. Caveat: teleporting it gives MuJoCo no velocity for it, so
> fast or heavy pushes may be better as a real body welded to the mocap body.

You:

**Q4.1g** *Interview:* How do MuJoCo's contacts differ from Phase 3's
sequential impulses?

> Phase 3 treats contacts as hard: impulses one contact at a time, with a slop
> for leftover overlap. MuJoCo treats contacts as slightly soft (compliant):
> a stiff spring-damper allowing tiny overlap, set by solref and solimp, and
> solves all contacts together as one optimisation. Smooth and stable, which
> suits control and learning.

You:

**Q4.1h** The trial's 250-object heap cost 18 ms per step when settled. What
was wrong and what fixed it?

> Hundreds of resting contacts were all solved every step at full cost. Turning
> on sleeping removed settled bodies from the solve: 0.02 ms per step.

You:

**Q4.1i** Setting a geom's second friction number didn't change rolling. Why,
and what's the general lesson?

> Geom friction is (sliding, twisting, rolling); the header comment said
> otherwise. Printing the friction the contact actually used showed it.
> Lesson: when a setting seems to do nothing, print what the engine received.

You:

## P4.2 Fetch MuJoCo

**Q4.2a** Why pin a dependency by the archive's SHA-256 rather than just a tag?

> A tag can be moved to different code; a hash identifies the exact bytes.
> If the download differs, the build stops instead of silently using other
> code. Same build everywhere, which reproducible results depend on.

You:

**Q4.2b** *Interview:* What's the difference between linking a library
PUBLIC and PRIVATE in CMake, and why is MuJoCo PRIVATE in the core?

> PUBLIC passes its include paths and link on to anything that links the
> core; PRIVATE keeps them to the core's own files. No core header includes
> MuJoCo, so the rest of the program can't depend on it by accident: the
> engine stays behind RubbleSim's own interface.

You:

**Q4.2c** *Interview:* Static versus shared library: trade-offs?

> Static: copied into the executable, self-contained, nothing to ship or
> mismatch. Shared: loaded at start-up, smaller executables and one copy in
> memory, but it must be found (rpath) and its version must match the headers.

You:

**Q4.2d** Why compile MuJoCo with -O2 in our Debug build?

> We debug our own code, not MuJoCo's, so we don't need its unoptimised
> line-by-line form, and unoptimised physics would make Debug tests and the
> app slow. A generator expression adds -O2 for MuJoCo only, in Debug only.

You:

**Q4.2e** What does `mj_version() == mjVERSION_HEADER` check?

> That the MuJoCo headers our code was compiled with match the library loaded
> at run time. A mismatch means a stale build whose structure layouts could
> differ, so nothing should run.

You:

## P4.3 The physics engine switch

**Q4.3a** What does the World still do itself, and what does it hand to the
engine? Why split it that way?

> The World drives the pusher from the command, records the command and counts
> the tick; the engine finds and resolves contacts and moves everything. The
> World's parts are identical for every engine, so keeping them in one place
> means no engine can do them differently.

You:

**Q4.3b** *Interview:* What do `virtual`, `= 0`, `override` and `final` each
mean?

> virtual: calls through a base pointer or reference run the real type's
> version. = 0: pure virtual, no version here, so the class is abstract.
> override: the compiler checks this really replaces a base function.
> final: nothing may derive from this class (or override this function).

You:

**Q4.3c** *Interview:* How does a virtual call work, and what does it cost?

> Each class with virtual functions has a table of function addresses (the
> vtable); each object has a hidden pointer to its class's table. A call
> follows the pointer, looks up the entry and calls it indirectly. Cost: a
> pointer per object, an indirect call that usually can't be inlined. Once per
> step it's negligible; that's why the interface steps the whole world.

You:

**Q4.3d** *Interview:* Why must `PhysicsBackend` have a virtual destructor?

> The World deletes its engine through a base pointer. Without a virtual
> destructor only the base part is destroyed (undefined behaviour), so the
> engine's own resources, like MuJoCo's model and data, would leak. Clang warns
> about it from inside unique_ptr.

You:

**Q4.3e** *Interview:* World holds a `unique_ptr`. How did copying Worlds keep
working?

> unique_ptr can't be copied, so World writes its copy constructor and copy
> assignment: copy settings and state, and give the copy its own engine via a
> virtual clone(). Assignment clones first so a failure leaves the World
> unchanged (strong exception guarantee). Moves and the destructor are
> defaulted; all five are declared (rule of five).

You:

**Q4.3f** What is slicing, and how does `PhysicsBackend` prevent it?

> Copying a derived object into a base-type variable keeps only the base part.
> The base's copy constructor is protected: engines can use it inside clone(),
> outside code can't copy a PhysicsBackend by value.

You:

**Q4.3g** *Interview:* Why a virtual interface rather than `std::variant` or a
template parameter?

> The engine is chosen at run time from a scenario file, which rules out
> templates. A variant would avoid the heap and copy for free but makes every
> engine's type visible to every user and must be edited per engine; the
> interface keeps MuJoCo out of every header but its backend. One call per
> step makes the virtual cost irrelevant.

You:

**Q4.3h** How do you know the refactor didn't change the physics?

> A characterisation test: before the change, 15 scripted runs (five scenes,
> three seeds, 900 steps) dumped the raw bytes of objects, contacts and
> strengths; after it, the same program gave an identical file. Plus all 241
> earlier tests, and planted bugs to show the new tests can fail.

You:

**Q4.3i** What is a fake engine used for in the tests?

> To test the World's side of the contract without physics: it records each
> call (ticks seen, pusher velocity, clone count) and does something trivial
> (moves everything 1 m), so the tests check call order, tick counting and
> cloning directly. Handing a component a stand-in like this is dependency
> injection.

You:

## P4.4 Rotation in the world state

**Q4.4a** Why store orientation as a quaternion instead of the three angles
we had?

> Angles are easy to write but awkward to work with: turns combine in a fixed
> order, the same facing has several angle sets, and at 90° tilt two angles
> turn about the same axis (gimbal lock). A unit quaternion has none of these
> problems, combines turns by multiplication, and is what MuJoCo stores, so
> the backend copies four numbers instead of converting.

You:

**Q4.4b** What does `angleAxis(z, Z) * angleAxis(y, Y) * angleAxis(x, X)`
do, and why that order?

> It builds one rotation that turns about X first, then Y, then Z: products
> act right to left, like matrices. That's the order the old matrix code used,
> so scenario files keep their meaning; a test compares all 16 matrix entries
> with the old three-matrix result.

You:

**Q4.4c** What is angular velocity, and why is it a vector and not a
quaternion?

> How fast and about which axis an object spins: the vector points along the
> axis (right-hand rule) and its length is the rate in rad/s. A rate isn't a
> facing; it's what you integrate to change the facing:
> q ← normalise(q + ½·(0, ω)·q·dt).

You:

**Q4.4d** What does the box engine do with rotation and spin, and why?

> Rotation is never written, so it stays as the object started; angular
> velocity is set to zero at the start of every step. The box engine can't
> turn things, and a state that says "spinning" while nothing turns would be
> lying to the renderer, snapshots and exports.

You:

**Q4.4e** *Interview:* How do you guarantee a struct has no padding bytes,
and why would you care?

> `static_assert(sizeof(Object) == sum of sizeof each member)` plus
> `is_trivially_copyable`. Padding bytes hold whatever was in memory, so
> hashing or comparing the struct as raw bytes would give different answers
> for equal objects; replay and state hashes (Phase 6) depend on it.

You:

**Q4.4f** Why did the pusher's heading move into the `Pusher` struct?

> It used to be the y angle of the blade's three angles. A quaternion has no
> separate y angle to edit, so the heading is kept as its own number in the
> world state and the blade's rotation is rebuilt from it each step
> (`headingRotation`). `headingOf` reads it back from a pre-turned blade when
> the pusher is set.

You:

**Q4.4g** *Interview:* The refactor changed 624 of 31,229 recorded numbers,
by at most 2.4e-7. Is that a bug?

> No: one quaternion-made matrix rounds differently from three rotation
> matrices multiplied together, in the last bit of a float, and only for
> objects that start turned. Determinism means the same build gives the same
> bits; a code change can change bits, so replays are tied to the build that
> recorded them. The important thing was measuring it and explaining it.

You:

**Q4.4h** GLM's `quat{0, 0, 0, 1}`: what turn is it?

> GLM's constructor takes w first, so that's w = 0, z = 1: a half turn about
> z, not "no turn". The identity is `{1, 0, 0, 0}`.

You:

## P4.5 Shapes and materials

**Q4.5a** What does each number of `"size"` mean for a sphere, a cylinder and
a capsule?

> Sphere: all three are the diameter. Cylinder: x and z the diameter, y the
> length. Capsule: x and z the diameter, y the whole length including both
> rounded ends, so it is at least the diameter.

You:

**Q4.5b** Why reject a sphere whose three sizes differ, instead of drawing
it stretched?

> MuJoCo's spheres, cylinders and capsules are truly round. Accepting an
> egg-shaped "sphere" would mean the physics silently uses a different shape
> from the file. Rejecting it when the file is read gives a clear message with
> the exact place in the file.

You:

**Q4.5c** How is mass worked out from a density? Give the capsule's volume.

> mass = density × volume. Capsule: πr² × (length − 2r) for the straight
> middle, plus 4/3·πr³ for the two half-ball ends together.

You:

**Q4.5d** Why does the football in `shapes_test.json` give a mass and not a
density?

> Density × volume assumes a solid object; a football is hollow, so it would
> come out about 30 times too heavy (a solid ball of rubber). The same goes
> for the lead pipe. Hollow objects also roll differently (inertia 2/3·mr²
> instead of 2/5), which P4.6 handles.

You:

**Q4.5e** *Interview:* Rolling friction has units of metres. Why?

> It's the distance by which the normal force effectively sits ahead of the
> contact point, as the ball and floor squash: resisting torque = μ_roll ×
> normal force. A torque divided by a force is a length. Sliding friction is
> a force divided by a force, so it has no unit.

You:

**Q4.5f** *Interview:* How do you stop a config file from contradicting
itself, like giving both a mass and a density?

> Model the choice explicitly (an optional density; mass otherwise) and make
> the reader reject both together, with the location. One way to say each
> thing: the code never has to guess which one wins.

You:

## P4.6 Build the MuJoCo model

**Q4.6a** *Interview:* How do you convert a y-up vector and quaternion to a
z-up engine, and what goes wrong if you just swap y and z?

> A quarter turn about x: (x, y, z) → (x, −z, y), and a quaternion's axis part
> the same way, (w, x, y, z) → (w, x, −z, y). Swapping without the minus is a
> mirror: it changes handedness, so rotations come out turning the wrong way.

You:

**Q4.6b** What does each kind of RubbleSim object become in MuJoCo?

> Static: a geom on the world body. Free: a body with a free joint and one
> geom (with mass). Kinematic (the pusher): a mocap body, moved by setting its
> position; contacts don't push it.

You:

**Q4.6c** What does a free joint allow, and how many velocity numbers does
a scene with 7 free bodies have?

> All six ways to move: three slides and three turns. 7 × 6 = 42 (`nv`).
> Positions take 7 numbers each (3 position + 4 quaternion).

You:

**Q4.6d** Why does the builder take a `WorldState` rather than a `Scenario`?

> The backend only ever sees the world state (P4.3). Building from the state
> works for anything that is a world: a scenario, a restored snapshot, a test
> world made by hand.

You:

**Q4.6e** *Interview:* How do you manage a C library's objects from C++?

> `std::unique_ptr<T, Deleter>` with a small deleter struct that calls the
> library's free function, so the object is freed exactly once on every path,
> including exceptions (RAII). A stateless struct adds no size.

You:

**Q4.6f** Why give free objects geom priority 1?

> When two geoms touch, MuJoCo takes the larger friction by default. The
> ground has friction 1, so every object would grip hard. With a higher
> priority, the free object's own friction, contact settings and condim are
> used against the scenery.

You:

**Q4.6g** Why does `restitution` not reach MuJoCo?

> Bounce in MuJoCo means a lightly damped contact spring. At 120 steps a
> second those springs gain energy (a ball dropped 1 m came back 4× faster
> than it fell at restitution 0.7, 50× at 0.9). Contacts stay critically damped; real bounce needs
> about 500 steps a second or more.

You:

**Q4.6h** What does MuJoCo work out for you when it compiles the model?

> Each body's mass and inertia tensor from its geoms' shapes and masses (or
> densities), sizes and positions in its own form, and checks everything:
> an invalid model fails to compile with a message (`mjs_getError`).

You:

**Q4.6i** *Interview:* The pusher is a mocap body. What does that mean for
walls?

> MuJoCo makes no contacts between two things fixed to the world, and a mocap
> body counts as fixed. So the blade passes through walls; the step code
> (P4.7) has to stop it, as the box engine's pusher rules do.

You:

## P4.7 Step and sync

**Q4.7a** *Interview:* MuJoCo has its own copy of the world. Which copy is
the master, and when do you copy between them?

> MuJoCo's `mjData` between steps (doubles, warm start, sleep state). After
> every step its results are copied into RubbleSim's state for rendering,
> tests and snapshots. RubbleSim's state is written into MuJoCo only when it
> was changed from outside (restore, a velocity set by hand), detected by
> comparing it with what the backend last wrote.

You:

**Q4.7b** Why not write RubbleSim's state into MuJoCo before every step?

> It would round MuJoCo's doubles to floats every step and throw away its
> warm start (last step's forces), making it slower to converge and less
> precise. Only real outside changes need a reload.

You:

**Q4.7c** Why was the pusher changed from a mocap body to a body with
motors?

> A mocap body counts as fixed to the world, and MuJoCo makes no contacts
> between fixed things, so the blade drove through walls. A weld to a mocap
> target was held back by the weld's damping (1.7 of 2 m/s). Motors with
> force limits give the commanded speed when free and stall against walls
> and pinned crates, like a real robot.

You:

**Q4.7d** What does a velocity servo do, and why does it need a force
limit?

> Force = gain × (commanded − actual speed): it settles at the commanded
> speed. Without a limit, pushing a crate into a wall it would apply ever
> larger forces, squeezing the crate into the wall.

You:

**Q4.7e** Why read `qpos` and not `xpos` after `mj_step`?

> `mj_step` computes world poses (`xpos`, `xquat`) at the start of the step,
> before integrating, so afterwards they are one step old. `qpos` and `qvel`
> are updated by the integration itself.

You:

**Q4.7f** A free joint's angular velocity: which axes is it in, and how do
you get world axes?

> The body's own axes. Rotate it by the body's orientation quaternion
> (`mju_rotVecQuat(out, qvel + 3, qpos + 3)`).

You:

**Q4.7g** *Interview:* How did you choose MuJoCo's step size?

> By a stress test: 90 random 10 s drives in three scenes. One step per
> 120 Hz tick threw objects over walls in 18 of them (soft contacts with big
> overlaps push objects out upward); four substeps (480 Hz, near MuJoCo's
> 500 Hz default) gave none, at about 40 µs a tick.

You:

**Q4.7h** What does `nearestAngle` solve?

> Headings wrap at ±180°. Without it, a target of −179° from a hinge at 179°
> makes the motor swing 358° instead of 2°. It adds whole turns to the target
> to bring it within half a turn of the current angle.

You:

**Q4.7i** What happens when MuJoCo goes unstable, and what does the backend
do about it?

> MuJoCo prints a warning, counts it in `data->warning`, and resets the
> simulation to its start. The backend checks the count after stepping and
> throws, so the world never silently jumps back in time.

You:

**Q4.7j** How is a `MujocoBackend` copied, and why that way?

> The compiled model is read-only, so copies share it (`shared_ptr<const>`).
> `mjData` is deep-copied with `mj_copyData`, including warm start and sleep
> state, so a copied world continues byte for byte like the original.

You:

**Q4.7k** *Interview:* Does restoring a snapshot replay exactly on MuJoCo?

> Not yet: snapshots hold RubbleSim's floats, not MuJoCo's doubles, warm
> start or sleep state, so a restored run is close but not bit-identical to
> the original (two restores of the same snapshot do agree). Exact replay
> needs MuJoCo's state in the snapshot, or replaying from tick 0 (Phase 6).

You:

## P4.8 Contacts and sleeping

**Q4.8a** A crate rests on another. How many contacts does MuJoCo report,
and how many records does RubbleSim make?

> MuJoCo: four, one per corner of the touching faces (per substep).
> RubbleSim: one record for the pair, combining all points over the tick's
> 4 substeps.

You:

**Q4.8b** How is a record's strength computed from MuJoCo?

> Each point's normal force (from `mj_contactForce`) × the substep length =
> impulse; summed over points and substeps. Resting, it equals weight × tick.

You:

**Q4.8c** Why is the point a *push-weighted* average?

> Points pressing harder matter more: a crate tipping onto one edge presses
> mostly there. Equal corners average to the middle of the face.

You:

**Q4.8d** What happens to a settled stack's contacts in MuJoCo, and what did
RubbleSim do about it?

> MuJoCo stops checking contacts between sleeping bodies, so it reports none.
> RubbleSim keeps the pair's last contact while both stay asleep (or static),
> as the box engine does, with zero relative velocity. The tick they fall
> asleep is scaled up to the full tick.

You:

**Q4.8e** *Interview:* Why compute the sleep flag with your own rule instead
of reading MuJoCo's?

> MuJoCo sleeps bodies within a fraction of a second; the box engine after
> 0.5 s below 5 cm/s. Using one rule on both engines' velocities makes the
> settling-time metric comparable. MuJoCo's own sleeping still decides the
> physics.

You:

**Q4.8f** When the pair comes out of MuJoCo in the wrong order, what must
change besides the ids?

> The normal and the friction impulse both flip sign: the normal points from
> first to second, and friction is the impulse on second.

You:

**Q4.8g** *Interview:* The same seed gives different results in Debug and
Release builds. Why, and does it break determinism?

> The optimiser may fuse a multiply and an add into one instruction (one
> rounding instead of two), and the physics amplifies that last-bit
> difference. Each build is still deterministic with itself; replay files
> must record the build (or the compiler flags must forbid contraction).

You:

## P4.9 Draw what rotates

**Q4.9a** *Interview:* Why can't you draw capsules of different lengths by
scaling one capsule mesh?

> Scaling stretches everything along the axis, including the round ends,
> which would become ellipsoids. A longer capsule has a longer straight part
> but the same round ends.

You:

**Q4.9b** How does RubbleSim draw a capsule, and what happens when it is
lying on its side?

> A cylinder for the straight part (length − diameter) and a ball of the full
> diameter at each end, ±straight/2 along the capsule's own y axis turned by
> its rotation, so lying down the ends are to the sides. All pieces share the
> capsule's rotation.

You:

**Q4.9c** What is a sphere vertex's normal, and why?

> Its direction from the centre (the position divided by the radius): on a
> ball, "outward" at any point is away from the centre. It gives smooth
> shading.

You:

**Q4.9d** How does the signed-volume test prove a mesh is closed and faces
outward?

> Sum dot(a, b × c)/6 over triangles: each is the signed volume of the
> tetrahedron from the origin. Only if every triangle winds outward and there
> are no holes do they add up to the solid's volume (each part positive for
> a convex shape around the origin).

You:

**Q4.9e** *Interview:* How would you test that a renderer draws a ball and
not a cylinder, without looking at it?

> Draw offscreen with a known camera, project points that are inside a
> cylinder's outline but outside the ball's (the corners of the square), and
> check those pixels show the background, while the centre shows the ball's
> colour.

You:

## P4.10 Shape behaviour tests

**Q4.10a** A solid ball rolls at v with rolling friction μ_roll. How fast
does it slow down, and how far does it roll?

> a = μ_roll · g / (r · (1 + 2/5)); distance v² / (2a). With v = 2 m/s,
> r = 0.11 m, μ_roll = 0.005 m: 0.32 m/s², 6.3 m.

You:

**Q4.10b** A solid cylinder is launched sliding at 2 m/s across its length.
What speed does it end up rolling at, and why?

> 2/3 × 2 = 1.33 m/s: friction converts sliding into spin until v = ω r;
> angular momentum about the contact point gives v / (1 + I/(m r²)) with
> I = ½ m r².

You:

**Q4.10c** Launched along its length instead, where does it stop?

> It can't roll that way, so it slides: v² / (2 μ g) = 4 / (2 × 0.5 × 9.81)
> = 0.41 m.

You:

**Q4.10d** *Interview:* Your test of a formula fails by 13%. How do you
decide whether the engine or the test is wrong?

> Look at the whole curve, not one number. Here the slowing rate matched
> within 4% while rolling; the difference came from a soft tail at the very
> end. So measure the rate in the clean middle part, allow for the known
> softness, and write down why.

You:

**Q4.10e** Why compare two runs at every tick rather than only at the end?

> A difference could appear and then be hidden (objects coming to rest in
> the same place), and the first differing tick points at the cause.

You:

## P4.11 Compare the engines

**Q4.11a** *Interview:* What was the biggest difference between the two
engines on the tower, and why?

> The box engine's tower ended 2.4 m high, MuJoCo's one crate (0.6 m).
> Without rotation, crates drop straight down and land on each other again;
> with it they tip and tumble to the floor.

You:

**Q4.11b** Why did the comparison stop the pusher after three legs?

> MuJoCo's motor-driven blade keeps pressing when stalled in a corner and
> stirs the crates again, so "settling time" would measure the drive
> (12.7 s) rather than the physics. The box engine's blade just stops.

You:

**Q4.11c** Why does the box engine record 30 times more contacts over the
run?

> Its crates end stacked and keep pressing on each other, recorded every
> tick. MuJoCo's lie on the floor, and floor contacts aren't recorded.

You:

**Q4.11d** One MuJoCo run never settled. What was moving?

> A standing drum tipped half a degree, wobbling round its rim like a
> spinning coin (Euler's disk), its centre moving about 9 cm/s on a 3 mm
> circle, dying down very slowly. Our 5 cm/s sleep rule counts it as moving.

You:

**Q4.11e** *Interview:* How do you compare two chaotic simulations fairly?

> Same scenes, same inputs, the same metric definitions for both; several
> seeds and look at ranges, not one run; note that even build settings
> change single runs.

You:
