# Phase 10 quiz: demo polish

Answers are model answers; write your own under "You:" and mark it
confident or shaky.

## P10.1 Visual pass

**Q10.1a** Giving generated rubble a texture could have changed where
every piece lands. How, and how was it avoided?

> The pieces come from the seed's random stream. One extra random draw
> per textured piece (for a random tint, say) shifts every later draw, so
> later pieces get other sizes and places. The tint reuses the shade the
> piece already drew, so the stream is unchanged.

You:

**Q10.1b** Why did the demo rooms get a floor, walls and a rug but no
furniture?

> Furniture is a static box in the physics world (the robot can hit it),
> and the cutaway lowers a real wall. Floor and wall pictures and the rug
> are drawn only. The task was looks only, so only drawn-only parts were
> added.

You:

**Q10.1c** How is "the looks don't change the physics" proven?

> A unit test builds each demo scenario as shipped and again with every
> look stripped (no textures, room reduced to furniture and cutaway, no
> robot, no pixel look) and compares the worlds byte for byte. Headless
> runs before and after print the same report and state hashes.

You:

**Q10.1d** The panel's screenshot checks find things by pixel position.
How did they survive the compact redesign?

> `--expand-panel` draws the old full panel; the checks pass it, so they
> still measure the layout they were written for.

You:

**Q10.1e** *Interview:* "Your demo starts with no debug drawing. How does
someone debugging get it back?"

> Overlays are toggles in a bit set, 0–9 keys and a panel section. A named
> group, `--show debug` (or `--hide debug`), turns the everyday seven on
> together, so the clean view is the default and the debug view is one
> switch away.

You:

**Q10.1f** *Interview:* "Why is the immediate-mode UI a good fit for a
compact and an expanded panel?"

> The panel is described from scratch every frame by one function, so a
> variant is just different sizes and open flags behind a bool; there is
> no retained widget tree to rebuild or keep in sync.

You:
