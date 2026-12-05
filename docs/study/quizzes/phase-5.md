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

## P5.2 Bounds and sleep state

**Q5.2a** How does `addBox` find the 12 edges from 8 corners?

> Number corners 0 to 7 with one bit per axis (min or max). An edge joins
> corners that differ in exactly one bit; take each corner with that bit
> clear and join it to the corner with it set: 8 × 3 / 2 = 12.

You:

**Q5.2b** *Interview:* How do you stop debug lines on a surface from
z-fighting, and why not `glPolygonOffset`?

> Bias them towards the camera: here each end is moved 0.3% of the way to
> the eye in view space, which keeps it on the same pixel. `glPolygonOffset`
> only applies to filled polygons, not lines.

You:

**Q5.2c** Why do the two engines give different bounds for the same
object?

> The box engine collides every object as the AABB of its turned box, so
> that box is its exact collision shape. MuJoCo collides true shapes, so the
> tight box of the shape (a ball: ± radius) is the right one; the turned-cube
> box would be up to 1.7× too wide.

You:

**Q5.2d** A cylinder of radius r, half-length h, axis a (unit). How far
does it reach along world x?

> h·|a_x| + r·sqrt(1 − a_x²) = h·|a_x| + r·sqrt(a_y² + a_z²): the axis part
> plus the end discs' spread.

You:

**Q5.2e** Why compute sqrt(a_y² + a_z²) rather than sqrt(1 − a_x²)?

> When a_x is close to 1, 1 − a_x² subtracts nearly equal numbers and keeps
> only rounding noise (0.500035 instead of 0.5 in a test). Summing squares
> has no cancellation.

You:
