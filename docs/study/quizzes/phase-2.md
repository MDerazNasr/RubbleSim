# Quiz: Phase 2 (world, pusher and config)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note.

Lessons: [P2.1](../lessons/P2.1-object-state.md)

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
