# Phase 5 quiz: debug visualization

Model answers follow each question. Write your own answer under "You:" and
mark it confident or shaky.

## P5.1 Debug draw

**Q5.1a** *Interview:* Why batch debug lines into one draw call instead of
drawing each line?

> Each draw call costs CPU time in the driver (checking and sending state),
> often more than drawing the few pixels. One upload and one call for all
> lines costs about the same for 10 lines or 10,000.

You:

**Q5.1b** What do `GL_STATIC_DRAW` and `GL_DYNAMIC_DRAW` tell the driver,
and which does the debug buffer use?

> Hints about how often the data changes: static = uploaded once, drawn
> many times (meshes); dynamic = changed often (debug lines, refilled every
> frame).

You:

**Q5.1c** Why does the buffer grow by doubling, and never shrink?

> So a slowly growing number of lines doesn't reallocate every frame:
> after a few frames it is big enough and no GPU memory is allocated again
> (like `std::vector`).

You:

**Q5.1d** What is z-fighting, and how did it show up here?

> Two surfaces at the same depth: rounding decides per pixel which wins, so
> they flicker or break up. The axes drawn exactly on the floor did this;
> lifting them 1 cm fixed it.

You:

**Q5.1e** Lines with or without the depth test: what's the trade-off?

> With: hidden behind objects, so you can tell what is in front; things
> inside objects are hidden. Without: always visible, but depth is hard to
> read. RubbleSim uses the depth test.

You:

**Q5.1f** Why can't you just call `glLineWidth(3)` on macOS?

> The core profile there supports only width 1. Thick lines must be drawn
> as thin quads (two triangles) facing the camera.

You:
