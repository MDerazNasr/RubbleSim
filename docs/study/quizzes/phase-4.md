# Quiz: Phase 4 (MuJoCo backend)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note.

Lessons: [P4.1](../lessons/P4.1-mujoco-trial.md) · Concept notes:
[rotation-and-mujoco](../concepts/rotation-and-mujoco.md)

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
