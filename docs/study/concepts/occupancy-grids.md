# Occupancy grids: the floor as a map of cells

Used by: P7.1 (the grid), P7.2 (its view), P7.3 to P7.7 (scenario metrics
such as "path cleared"). Comes back in Phase 9 (sensor-style maps).

## The problem

A robot clearing rubble needs to answer simple questions about the floor:
where can I drive? Is the doorway open yet? How much of the corridor did I
clear? A list of 30 objects with positions doesn't answer them directly. A
**map** does: cut the floor into small squares (**cells**) and record, for
each, whether something stands on it.

That map is an **occupancy grid**, the most common map in mobile robotics
(introduced by Moravec and Elfes in the 1980s). Path planners such as A*
search it; navigation stacks such as ROS's `nav2` keep one (a "costmap");
game AI uses the same idea as a navigation grid.

## Cells and coordinates

The grid covers a rectangle of floor from `min` to `max` (x and z; y is up)
in square cells of side `s` (10 cm here):

```text
columns = ceil((max.x - min.x) / s)       rows = ceil((max.z - min.z) / s)
cell of a point p:   column = floor((p.x - min.x) / s), row = floor((p.z - min.z) / s)
centre of a cell:    min + (column + 0.5, row + 0.5) * s
```

- `ceil` for the size: a partial strip at the far edge is still a cell.
- `floor` (not a cast) for the cell of a point: casting -0.3 to an integer
  gives 0 (rounds towards zero), but the point is in cell -1.
- Stored as one flat array, row by row: index = row × columns + column.
  10 m × 10 m at 10 cm is 100 × 100 = 10,000 cells, one byte each.

**Resolution trade-off:** smaller cells follow shapes more closely but cost
memory (cells grow with 1 / s²) and time; bigger cells are coarse (a 5 cm
gap disappears in 10 cm cells). 10 cm is about a rubble piece's size.

## Rasterizing: which cells does an object cover?

**Rasterizing** means turning a shape into the cells (or pixels) it covers.
GPUs do it for every triangle; we do it for each object's footprint seen
from above. Two common rules:

| Rule | A cell is covered when | Effect |
| --- | --- | --- |
| **Centre sampling** (ours) | its centre lies inside the shape | the covered area is close to the true area; thin things between centres vanish |
| **Conservative** | any part of it overlaps the shape | never misses an obstacle; always over-covers by up to a cell on every side |

Centre sampling plus a **half-open** interval (the low edge counts, the high
edge doesn't: `[min, max)`) means two objects that touch never both claim
the cell on their shared edge, and objects tiling the floor cover each cell
exactly once. GPUs use the same idea (the "top-left rule") so neighbouring
triangles don't draw a shared edge twice.

For an interval `[a, b)` the centres inside it are the columns `i` with
`a ≤ min + (i + 0.5)s < b`, so `i` runs from `ceil((a − min)/s − 0.5)` up to
but not including `ceil((b − min)/s − 0.5)`. No loop over the whole grid:
each object visits only its own cells.

**Footprint = the bounds.** Each object covers its axis-aligned bounding
box seen from above. For a turned plank or the robot's angled blade that's
more than the real shape: the blade at 45° covers a square about 1.1 m on a
side instead of a 1.4 m × 0.15 m strip. Good enough to measure clearing;
a planner would want the true outline (rasterize the rotated rectangle).

**The floor:** it's a static box too, but lying in the floor (its top at
or below the floor height) it blocks nothing, so it's skipped.

## The four states

| State | Meaning |
| --- | --- |
| Free | nothing stands on it |
| Occupied | rubble or a wall stands on it |
| Robot | the robot stands on it (drawn last, so it wins over rubble its bounds overlap) |
| Cleared | movable rubble stood on it **at the start**, and nothing does now |

"Cleared" needs a memory of the start: the first update records which cells
movable objects covered (the **baseline**); later updates compare. Static
walls never move, so they can never be "cleared".

`countsIn(min, max)` counts the states in one rectangle, such as a doorway:
"path cleared %" in P7.3 is cleared ÷ (cleared + still occupied) there.

## Robotics versus ours

Real robots don't know where every object is; they **estimate** occupancy
from sensors (lidar, depth cameras), so each cell holds a probability,
usually as **log-odds** (`log(p / (1 − p))`), which turns repeated Bayesian
updates into additions. Our simulator knows the truth, so our cells are
certain. Phase 9 produces sensor-style maps where that difference matters.

Planners also **inflate** obstacles by the robot's radius, so the robot can
be treated as a point: a cell is unsafe if any obstacle is within one radius.

## Showing the map (P7.10)

A grid is easy to show because it already **is** a picture: one cell, one
pixel. Two views:

- **In the panel:** the map as a small image, one pixel a cell, coloured by
  state (free dark, occupied orange, robot blue, cleared green), with north
  (−z) at the top, the way a map is read. Two of them side by side:
  **Start** (the baseline, saved at the first update) and **Now**. The
  difference between them is exactly what the robot achieved, and green
  only ever appears in Now.
- **On the floor** (overlay 9): a coloured square drawn just above the floor
  for every cell that isn't free, cleared ones crossed, so the cleared path
  is visible in the scene itself, under the objects.

The pictures are rebuilt every frame from the grid (80 × 80 = 6,400
pixels, trivial) and uploaded as textures; the panel draws them with
`ImGui::Image`. Robotics tools such as RViz show occupancy grids the same
way: a coloured image laid on the ground plane.

## Measuring a cleared path (P7.11)

A scenario names a **path**: a rectangle of floor the robot must clear (for
the doorway, the blade's width plus a margin, from in front of the rubble
through the gap). Over the cells whose centres lie in it, three counts:

| Count | Meaning |
| --- | --- |
| blocked at start | cells something stood on at the baseline |
| blocked now | cells something stands on now |
| cleared | cells blocked by rubble at the start and free now |

From them, three percentages: **free now** (cells − blocked now, over
cells), **free at the start**, and **cleared** (cleared over blocked at
start). The robot itself never counts as blocking: it can drive off.

Why both "free" and "cleared"? Rubble can be pushed **into** the path from
the side: then cleared stays high while free drops. A path can also start
partly free. Reporting both tells the honest story.

Edge case: a path with nothing blocked at the start is 100% cleared (all of
nothing), not 0% or a division by zero.

## The map over time (P7.13)

One before/after number hides *how* the robot got there. Sampling the
path's clearance every 0.25 s gives a **time series**, and its shape tells
the story:

| Shape | Meaning |
| --- | --- |
| cleared rises, free stays level | clutter **shifted** along the path, not out of it |
| free jumps | something was shoved out of the path |
| both flat while the robot still pushes | **jammed** |

The narrow path shows all three: for 4 s the corridor stays about 78% free
while "cleared" climbs to 72% (the rubble is bulldozed ahead), then free
rises as pieces squeeze aside, then from 5.75 s nothing changes although
the drive pushes until 8 s: the pile has wedged between the walls.

**Finding the flat stretch.** Walk the samples, starting a run at each
sample; the run continues while the free share stays within half a
percentage point **of the run's first sample** (comparing with the previous
sample instead would let a slow creep pass as flat). Keep the longest run.

**Sampling on ticks.** 0.25 s is 30 ticks at 120 Hz. If time is kept as
a running sum, adding 1/120 thirty times gives 0.2499999..., so "is a
sample due?" allows a millionth of a second; without it every sample would
land a tick late. (Our world computes tick × timestep, which happens to
land a hair above, but the timeline shouldn't depend on that.)

## Exporting the map (P9.5)

The grid already lives in the core with no graphics, and P7.10 already
turned it into an image (one pixel per cell). Exporting is just saving
that image: `--occupancy map.png` works **headless**, with no window or
GPU at all, which is how a robot's mapping pipeline would run.

- **One pixel per cell**: 10 cm cells over a 10 × 10 m arena make a
  100 × 100 PNG. Scaling it up for viewing is the viewer's job; the file
  holds the data.
- **Colours are labels**: free (38, 36, 40), occupied (214, 128, 52),
  robot (70, 150, 240), cleared (90, 220, 110). The metadata (P9.8) will
  record this legend with the cell size and the corner's position, so a
  tool can turn pixels back into metres.
- **North at the top**: row 0 is the lowest z. ROS map images put +y at
  the top instead; converting is a flip, recorded in the metadata.

## A contact heatmap (P9.6)

The occupancy map says where things **are**; a heatmap says where they
**pushed**. Same cells over the floor, but each cell adds up a number over
the whole run:

- Every step, each contact has a point and a **normal impulse**: how hard
  the solver pushed the two objects apart that step, in newton-seconds
  (force × time). The impulse goes to the cell under the contact point.
- Added over the run, a cell's total is the force it saw, summed over time.
  A crate resting on another adds its weight × 1/120 s every step; a shove
  adds a lot at once.
- Only pushes count (impulses are never negative in our solver, but a
  planted "pull" would be clamped away).

**Picturing it.** Totals range over thousands of times (a resting
domino against the robot ramming a jam into a wall), so a linear colour
scale shows only the very hottest cell. A **logarithmic** scale,
log(1 + value / unit) / log(1 + largest / unit) with the unit a thousandth
of the largest, makes a thousandth of the maximum still visible (10% up the
ramp). The ramp runs black → red → orange → yellow → white ("hot metal").

What the four runs show: the doorway's heat is where the rubble was
shoved into and through the gap; the narrow path's hottest cells are
where the pile jammed between the walls (26,000 N s: the kinematic blade
pressing on an immovable jam).

## How to say it in an interview

- **Robotics:** "An occupancy grid of the arena at 10 cm: each object's
  footprint rasterized by centre sampling with half-open edges, the robot
  marked separately, and cells blocked at the start but free now marked
  cleared, which gives the path-cleared metric. A real robot would hold
  log-odds from sensors and inflate obstacles for planning; ours is ground
  truth."
- **Games/graphics:** "It's rasterization: centre sampling with a top-left
  style rule so touching footprints don't double-count, and each object
  only visits its own span of cells, computed in closed form."
- **C++/systems:** "A flat row-major `vector` of 1-byte states, `floor` not
  truncation for negative coordinates, `ceil` for partial edge cells, and
  `std::span<const Object>` input so it reads the world without copying."
