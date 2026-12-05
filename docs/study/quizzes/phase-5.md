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

## P5.3 Contacts and normals

**Q5.3a** What three things does a contact carry that the overlay draws, and
how is each one shown?

> The point (a small white cross), the normal (the direction of an orange
> arrow, from the first object towards the second) and the strength, the
> impulse the solver gave it (the arrow's length).

You:

**Q5.3b** *Interview:* The contact between two stacked crates is inside
both of them. How do you make it visible, and what must you be careful of?

> Draw it in an "on top" layer: after everything else, with the depth test
> switched off, then switch it back on. It must be drawn last, or anything
> drawn afterwards could cover it; and the depth test must be restored, or
> the next frame's scene is drawn wrongly.

You:

**Q5.3c** Why is the arrow's length based on the square root of the
strength, not the strength itself?

> Strengths range from about 1 N·s (resting) to hundreds (a crash). Linear
> scaling makes one end invisible or the other huge. With the square root,
> 100 times stronger is only 10 times longer. A 5 cm minimum keeps idle
> contacts visible; a 1 m cap keeps crashes on screen.

You:

**Q5.3d** How do you find a direction "to the side" of an arrow for its
head, and what goes wrong for a vertical arrow?

> Cross the arrow's direction with straight up. For a vertical arrow the two
> are parallel, the cross product is zero and normalising it gives NaN, so
> fall back to crossing with x.

You:

**Q5.3e** *Interview:* How does the renderer get the contacts without being
able to change the simulation?

> `FrameSnapshot` holds a `std::span<const Contact>`: a pointer and a length
> into the world's own contacts, read-only and not copied. It is valid until
> the world steps again, which the frame loop guarantees.

You:

**Q5.3f** Which planted bug could only the picture check catch, and why?

> Drawing the on-top layer with the depth test still on. The line data is
> identical; only the GPU's state differs, which unit tests (no OpenGL)
> can't see.

You:

## P5.4 Velocity arrows

**Q5.4a** Which objects get a velocity arrow, and why not the others?

> Awake objects that can move, and the pusher, if they move at least 1 cm/s.
> Static objects never move and sleeping ones are at rest, so their velocity
> is zero; under 1 cm/s the arrow would be invisible and its direction noise.

You:

**Q5.4b** How long is a velocity arrow, and why is it linear when the
contact arrows use a square root?

> Half a second of travel: the tip is where the centre would be 0.5 s later.
> The length is a physical distance, and speeds in the pile (0 to a few m/s)
> fit on screen. Contact strengths range over hundreds of times, so they
> need squashing.

You:

**Q5.4c** *Interview:* A crate should have come to rest but you suspect it
is creeping. How would the overlays show it?

> Its bounds stay green (awake) instead of turning blue, and it keeps a short
> cyan velocity arrow that never goes away, pointing the way it creeps.

You:

**Q5.4d** Why must the code skip near-zero speeds before computing the
arrow's direction?

> The direction is velocity / speed: at zero speed that divides by zero
> (NaN), and near zero it is dominated by rounding noise.

You:

**Q5.4e** The picture check expects the crate to have fallen 0.32 m after
30 steps. Where does that come from?

> Semi-implicit Euler: each step adds g·dt to the speed, then moves by the new
> speed × dt. After n steps the distance is g·dt²·(1 + 2 + … + n) =
> 9.81/120² × 465 = 0.317 m (slightly more than ½gt² = 0.307 m).

You:

## P5.5 Grid cells

**Q5.5a** Why are some cells drawn yellow and others dim?

> Yellow cells held two or more objects: only there does the grid compare
> objects. Dim cells held one, and cost only the entry.

You:

**Q5.5b** How does the grid know how many objects each cell held, without
extra work?

> Its entries are sorted by cell key, so each cell is a run of equal keys.
> It already walks those runs to compare objects; the run's length
> (end − start) is the count, saved as it finishes each run.

You:

**Q5.5c** How do you get a cell's coordinates back from its 64-bit key?

> Shift the key down (42 bits for x, 21 for y, 0 for z), mask the low 21
> bits, and subtract the 2^20 offset added when packing.

You:

**Q5.5d** *Interview:* Only one of your two physics engines has a grid. How
does the renderer get it without knowing which engine it is?

> The engine interface has a virtual `broadphaseGrid()` that returns
> nullptr by default; only the box engine overrides it. The world puts the
> cells in the snapshot if there is a grid. No `dynamic_cast`, no engine
> checks in the renderer.

You:

**Q5.5e** *Interview:* Looking at the grid view, how would you tell the cell
size is too small, or too large?

> Too small: each object fills many cells (lots of small cubes per crate;
> more entries and duplicates). Too large: many objects share each cell
> (big yellow cells holding several objects that don't touch, so many
> wasted comparisons).

You:

**Q5.5f** The walls show yellow cells at the arena's corners. Why, and does
it matter?

> Two walls are listed in the same corner cells, so the grid compares them,
> then rejects the pair because static objects never interact. A handful of
> wasted checks a step: harmless here, but the view makes it visible.

You:

## P5.6 Collision pairs and graph

**Q5.6a** *Interview:* What is an island in a physics engine, and what is it
used for?

> A connected component of the contact graph: loose objects joined by chains
> of contacts. Used to sleep and wake a pile together, to solve independent
> piles separately (or in parallel), and for debugging.

You:

**Q5.6b** Why don't static objects and the pusher join islands?

> They can't be moved by the objects touching them, so no push travels
> through them. Counting them would merge every crate on the floor into one
> island.

You:

**Q5.6c** *Interview:* Explain union-find and its two speed-ups.

> Each element has a parent; following parents leads to the set's root.
> Union joins two roots. Path compression (or halving) shortens paths as you
> walk them; union by size or rank keeps trees shallow. Together: nearly
> constant time per operation (inverse Ackermann).

You:

**Q5.6d** How does RubbleSim make the group numbers independent of the
order of the contacts?

> It walks object ids in order and gives a group the next number when it
> meets the group's first member, looked up by root. Which object became the
> root never matters.

You:

**Q5.6e** Why does a wall get no half of a link line?

> Its centre can be metres from the contact; the line would cross the arena.
> The crate's half, from its centre to the contact point, already shows the
> link.

You:

**Q5.6f** Some doorway pairs show 5.0 mm depth and 0 push. Bug?

> No: they overlapped from the start; position correction only removes
> overlap beyond the 5 mm slop, and nothing presses them together, so they
> rest at the slop with no push.

You:

**Q5.6g** How does the panel stay fast with thousands of contacts?

> ImGui's list clipper: the table has a fixed height and only the visible
> rows are laid out and drawn.

You:

## P5.7 Object IDs

**Q5.7a** *Interview:* How do you turn a 3D world point into a screen
pixel?

> clip = projection × view × (p, 1); if clip.w ≤ 0 it's behind the camera;
> ndc = clip.xyz / clip.w; off screen if |ndc.x| or |ndc.y| > 1 or
> ndc.z > 1; pixel = ((ndc.x + 1)/2 × width, (1 − ndc.y)/2 × height).

You:

**Q5.7b** What goes wrong without the `w ≤ 0` check?

> Points behind the camera divide by a negative w and land mirrored on
> screen, so things behind you get labels in front of you.

You:

**Q5.7c** Why is the y coordinate flipped?

> NDC y points up, but screen rows (and ImGui) count down from the top.

You:

**Q5.7d** Why sort labels far to near?

> 2D text has no depth test; whatever is drawn last is on top. Drawing far
> first lets near labels cover far ones (the painter's algorithm).

You:

**Q5.7e** *Interview:* On a Retina display, what size do you project with,
and why?

> The size the 2D layer draws in: ImGui's display size in window units,
> which is half the framebuffer's pixels on a 2× display. Mixing them puts
> labels in the wrong place.

You:

**Q5.7f** Why are labels pinned to the top of the bounds and not the centre?

> At the centre the label would hide the object it names; above it, both
> are visible.

You:

## P5.8 Trajectory trails

**Q5.8a** *Interview:* Why do the trails live outside the world state?

> The world holds only the present, which keeps snapshots, copies and
> replays simple. History is only needed for a debug view, so the app keeps
> it beside the world and feeds it each frame.

You:

**Q5.8b** Why sample by simulation tick rather than by frame?

> Frame rates vary (60, 144, hitches) and a frame may run one or several
> steps. Sampling every 4 ticks gives the same trail regardless.

You:

**Q5.8c** How is the trail's memory kept bounded?

> Each object keeps only samples from the last 240 ticks: new ones are
> pushed at the back, old ones popped from the front (a sliding window in a
> deque), so at most 61 samples each.

You:

**Q5.8d** How does the trail know the scene was reset, and what does it do?

> The tick goes backwards. It clears every trail, so the old path isn't
> joined to the new one.

You:

**Q5.8e** How does a still picture show which way an object went?

> Each segment is coloured by its age, bright for the newest, fading to dim
> for the oldest: the bright end is where it is now.

You:

## P5.9 Overlay toggles

**Q5.9a** How do the keys, the panel and the command line stay in
agreement about the overlays?

> They all read one table (`overlayList`) giving each overlay's name, title,
> key and starting state. Adding an overlay is one enum value and one row.

You:

**Q5.9b** Why do the grid cells start off?

> They fill the picture with cubes; they are only needed when tuning the
> broadphase. The other overlays are small and readable.

You:

**Q5.9c** *Interview:* Does switching an overlay off save any work?

> Yes: an overlay that is off adds no lines, so nothing is collected,
> uploaded or drawn for it.

You:

**Q5.9d** Why does the panel return an action instead of changing the
settings itself?

> The application owns the state; the panel only describes what was
> clicked. The same change can then come from a key, a checkbox or the
> command line, and the panel never touches the simulation.

You:

**Q5.9e** What can't the automated tests check here, and how would you
check it?

> The number keys: they need a real window and keyboard. Run the app and
> press 1 to 8. (A test could inject key events through GLFW, but the
> mapping is two lines.)

You:

## P5.10 Timing panel

**Q5.10a** How does `ScopedTimer` measure a block, and why can't it be left
running?

> It reads `steady_clock` in its constructor and again in its destructor,
> adding the difference to a total. C++ runs the destructor whenever the
> block is left (the closing brace, a `return`, an exception), so the
> measurement always ends. This is RAII.

You:

**Q5.10b** Why does the timer add to the total (`+=`) instead of setting it?

> The same total collects several blocks (the contact time is three blocks
> of one step) and several steps (a frame runs about two steps at 60 Hz).

You:

**Q5.10c** *Interview:* Why measure with `steady_clock` and not
`system_clock`?

> `steady_clock` only moves forward at a steady rate. `system_clock` is the
> calendar time and can jump when the computer syncs its clock, giving
> negative or huge durations.

You:

**Q5.10d** *Interview:* Why show frame time in milliseconds rather than
frames per second?

> Costs add in milliseconds; FPS is the reciprocal, so the same FPS drop
> means very different amounts of work (60→50 FPS is 3.3 ms, 30→20 FPS is
> 17 ms).

You:

**Q5.10e** Why does the panel show the worst frame as well as the average?

> Averages hide hitches: one 100 ms freeze among 59 frames of 16 ms averages
> 17.4 ms, but the user sees the freeze.

You:

**Q5.10f** How does the ring buffer find its oldest value, and what does
pushing cost?

> It keeps `next` (where the next value goes) and `count`. Until it is full
> the oldest is at 0; once full it is at `next`, the place about to be
> overwritten. Pushing writes one slot and moves `next` on, wrapping with
> `%`: O(1), no allocation.

You:

**Q5.10g** *Interview:* The panel's "Render (CPU)" row says 0.3 ms. Does that
mean the GPU draws the frame in 0.3 ms?

> No. OpenGL queues commands; the GPU runs them later. The CPU timer only
> measures issuing the draw calls. GPU time needs timer queries
> (`glQueryCounter`, `GL_TIMESTAMP`) read back a frame or two later.

You:

**Q5.10h** The frame time is 16.7 ms but simulation plus render is 1 ms.
Where is the rest?

> Waiting for vsync: `glfwSwapBuffers` waits for the screen's next refresh
> (60 Hz). The difference is headroom.

You:

**Q5.10i** Why is the candidate count useful next to the broadphase time?

> Time depends on the machine and how busy it is; counts don't. If the
> broadphase time rises, the count says whether there is more to check (a
> pile formed) or each check got slower. A pair sharing several cells is
> checked, and counted, in each.

You:

**Q5.10j** *Interview:* Could adding timers change the simulation's
results? How did we make sure they don't?

> Only if the simulation read them. The timings are written, never read by
> the physics, so results don't depend on how long anything took. A test
> runs two worlds with different pauses between steps and checks they end
> the same; replay (Phase 6) depends on this.

You:
