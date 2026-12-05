# Phase 7 quiz: scenarios and occupancy

Model answers follow each question. Write your own answer under "You:" and
mark it confident or shaky.

## P7.1 Occupancy grid

**Q7.1a** *Interview:* What is an occupancy grid, and what is it used for?

> A map of the floor cut into square cells, each saying whether something
> occupies it. Path planners search it (A*), navigation stacks keep one as
> a costmap; here it also measures how much rubble was cleared.

You:

**Q7.1b** How do you find the cell holding a point, and why `floor` rather
than a cast to `int`?

> column = floor((x − min.x) / size), row likewise with z. A cast truncates
> towards zero, so −0.3 would become cell 0 instead of −1.

You:

**Q7.1c** Why `ceil` when working out the number of columns?

> A partial strip of floor at the far edge still needs a cell.

You:

**Q7.1d** *Interview:* Centre sampling or conservative rasterization: what
does each do, and which did we use?

> Centre sampling covers a cell if its centre is inside the shape (close to
> the true area; thin things between centres vanish). Conservative covers
> any cell the shape touches (never misses an obstacle, over-covers). We use
> centre sampling, which suits measuring area cleared.

You:

**Q7.1e** Why is the interval half-open, `[min, max)`?

> So two objects that touch don't both claim the cell whose centre is on
> their shared edge: each cell is counted once. GPUs' top-left rule does
> the same for triangles.

You:

**Q7.1f** Work out which columns a box from x = 0.1 to 0.2 covers in 0.5 m
cells starting at x = 0.

> Centres are at 0.25, 0.75, ... None lies in [0.1, 0.2): it covers no
> cells. (first = ceil(0.2 − 0.5) = 0, end = ceil(0.4 − 0.5) = 0.)

You:

**Q7.1g** What does "Cleared" mean exactly, and why do walls never clear?

> Movable rubble covered the cell in the first update (the baseline) and
> nothing covers it now. Walls are static: they never move, so they never
> leave a cell.

You:

**Q7.1h** Why is the robot drawn in a second pass?

> So its cells say Robot even where its bounds overlap rubble's; otherwise
> the order of the object list would decide.

You:

**Q7.1i** The robot's blade covers 0.3% of cells at the start and 1.2%
after turning. Why?

> Footprints are axis-aligned bounds: a 1.4 m × 0.15 m blade turned 45°
> has bounds about 1.1 m square. The real outline would need the rotated
> rectangle rasterized.

You:

**Q7.1j** *Interview:* How would a real robot's occupancy grid differ?

> It estimates occupancy from sensors, so cells hold probabilities, usually
> log-odds updated by addition; and planners inflate obstacles by the
> robot's radius. Ours is ground truth from the simulation.

You:
