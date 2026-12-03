# Quiz: Phase 2 (world, pusher and config)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note.

Lessons: [P2.1](../lessons/P2.1-object-state.md) ·
[P2.2](../lessons/P2.2-world-class.md) · Concept note:
[simulation-loop.md](../concepts/simulation-loop.md)

## P2.1 Object state

**Q2.1a** *Interview:* Why do physics engines store inverse mass?

> Impulses change velocity by impulse × (1 / mass), so storing the inverse saves
> divisions. Static objects get 0, which acts like infinite mass with no special
> case and no division by zero.

You:

**Q2.1b** What is sleeping, and why does it matter?

> Bodies that have been at rest for a while are skipped until something touches
> them. It saves work and stops tiny jitter in settled piles.

You:

**Q2.1c** *Interview:* What does trivially copyable mean, and why does RubbleSim
require it for `Object`?

> The type can be copied by copying its bytes: no pointers that need fixing, no
> custom copy code. Snapshots then copy the world with memcpy and hashes read
> its bytes. A static_assert stops the build if someone adds, say, a
> std::vector.

You:

**Q2.1d** Why do objects refer to each other by id rather than pointer?

> Ids stay valid when the vector grows or the world is copied, can be saved to a
> file, and keep the object plain data. Pointers would dangle or point into the
> old copy.

You:

**Q2.1e** Why does `Shape` live in `sim/` and not `rendering/`?

> The simulation needs it, and the core must not depend on rendering code. Data
> flows from simulation to renderer, so the renderer includes sim headers, not
> the other way round.

You:

## P2.2 World class `[core]`

**Q2.2a** *Interview:* What does it mean for a simulation to be deterministic,
and what breaks it?

> Same initial state and same inputs give identical results every run. Breakers:
> wall-clock time or frame time inside the step, unseeded randomness, iteration
> order that varies (unordered containers, threads), compiler options that
> change floating-point maths (fast-math, fused multiply-add).

You:

**Q2.2b** Why a fixed timestep instead of the frame time?

> Results would depend on frame rate, so no two runs match, and one long frame
> makes a huge step where objects pass through each other or explode. A fixed
> step behaves the same every run.

You:

**Q2.2c** Why is all changing state in one `WorldState` struct?

> Copying it is a complete snapshot and assigning it back is a restore. Anything
> kept elsewhere would be missed, so a restored world would drift.

You:

**Q2.2d** Why is `timestep` not part of `WorldState`?

> It never changes during a run; it is part of the setup. State is what changes
> from tick to tick.

You:

**Q2.2e** Why does an object's id equal its index, and what does that rule out?

> `objects()[id]` finds it instantly. It rules out deleting objects from the
> middle of the vector, which would shift indices; ids are never reused.

You:

**Q2.2f** Walk through `step` line by line.

> Loop over objects by reference in id order; skip static and sleeping ones; add
> velocity × timestep to the position; store the command; add one to the tick.

You:

**Q2.2g** *Interview:* 120 steps of 1/120 s at 1 m/s gives 0.99999 m. Is that a
determinism bug?

> No. Floating-point rounding makes it inexact, but the same operations in the
> same order give the same 0.99999 every run. Tests compare against hand values
> with a tolerance, and compare two runs exactly.

You:

**Q2.2h** What does `explicit` on the constructor prevent?

> Implicit conversion from float to World, such as `World w = 0.5F;` or passing
> a float where a World is expected.

You:
