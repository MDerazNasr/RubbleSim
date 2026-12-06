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

## P7.2 Textures

**Q7.2a** *Interview:* What are texture coordinates, and how do they get
from vertices to pixels?

> A 2D position in the picture (0 to 1 across and down) stored per vertex.
> The rasterizer interpolates them across each triangle, so every pixel
> knows where to sample the texture.

You:

**Q7.2b** Describe the box's texture layout and why every face is "upright
from outside".

> A 3 × 2 atlas: front, right, back over left, top, bottom. Each face's
> picture has +Y up (the top: far side up; the bottom: near side up) and
> right = up × normal, so pictures read normally when you look at the face.

You:

**Q7.2c** What is a seam, and why does the cylinder have two extra
vertices?

> Where the unwrapped surface is cut, one point needs two texture
> coordinates (u = 0 and u = 1). A vertex holds one, so the seam's vertices
> are duplicated with the second coordinate.

You:

**Q7.2d** *Interview:* Nearest or linear filtering for pixel art, and why?

> Nearest: each texel stays a crisp square. Linear blends neighbouring
> texels and blurs the pixels. (The test checks the crate's face shows
> exactly two colours.)

You:

**Q7.2e** Why clamp rather than repeat at the texture's edges here?

> Each face uses a cell of an atlas; repeating could pull in pixels from the
> opposite edge or a neighbouring cell at a face's border.

You:

**Q7.2f** PNG rows start at the top, OpenGL's t = 0 is the first row
uploaded. How does RubbleSim avoid upside-down textures?

> It counts t from the top everywhere (vertex coordinates and images) and
> uploads rows as they are. The rule is written down once (MeshData.h).

You:

**Q7.2g** What does `discard` do in the fragment shader, and why use it?

> Produces no pixel and no depth for that fragment. Clear texels become
> holes, so sprite cut-outs show what's behind.

You:

**Q7.2h** Why is the texture's colour multiplied by `objectColor`?

> A tint: white leaves the texture as it is; another colour recolours it,
> so one texture serves many variants.

You:

**Q7.2i** *Interview:* How does stb_image get compiled, and who frees its
memory?

> It's header-only: one .cpp defines STB_IMAGE_IMPLEMENTATION before the
> include to compile the code. Its malloc'd pixels are held by a
> `unique_ptr` with `stbi_image_free` as the deleter, then copied into
> our `Image`.

You:

## P7.3 Asset pack

**Q7.3a** Why draw the textures with a script instead of a paint program?

> Reproducible (same bytes every run, checked by a test), reviewable as code
> diffs, and the script knows each shape's layout exactly.

You:

**Q7.3b** How is the soccer ball's pattern made, and why decide it in 3D
rather than on the flat map?

> Each texel is turned into a 3D direction; texels nearest one of the 12
> icosahedron corners are black pentagons, and where two cell centres are
> almost equally near is a seam. Working in 3D avoids the map's stretching
> near the poles.

You:

**Q7.3c** How does one toy-block texture give blocks of any colour?

> It's drawn in greys with black features; the object's colour multiplies
> it (the tint), so grey becomes the colour and black stays black.

You:

**Q7.3d** *Interview:* What does CC BY 4.0 require, and how does the
project meet it?

> Credit the author, link the licence, say what was changed. `CREDITS.md`
> names Jana Ochse / 2D!PIXX, links CC BY 4.0, and lists the cut-out and
> changed pieces; the licence file is kept; a test checks both.

You:

**Q7.3e** Why may the project copy the tileset's pixels but not the
watermarked sprites'?

> The tileset's licence allows it; the others have no licence (or are
> stock images), so only their style (pixel scale, palette, outlines),
> which isn't protected, is reused.

You:

**Q7.3f** What does the regeneration check catch that the others don't?

> The committed PNGs and the script drifting apart (someone edits one and
> not the other), and hidden randomness (an unseeded generator).

You:

## P7.4 Object catalogue

**Q7.4a** Why keep object properties in a catalogue instead of in each
scenario?

> One place for each kind's real numbers: every scenario uses the same
> barrel, a mistake is fixed once, and the values can be checked against
> reality.

You:

**Q7.4b** Why is giving `"mass"` alongside `"kind"` an error rather than an
override?

> The kind decides the physics; two sources for one value invite confusion
> about which wins. Scenarios may only change presentation (pose, tint,
> static).

You:

**Q7.4c** *Interview:* A test expected the ice to slide 1.02 m and it slid
0.32 m. What was wrong?

> The test: friction combines both surfaces as sqrt(μ_ice × μ_floor) =
> sqrt(0.05 × 0.5) = 0.158, so v²/(2μg) = 0.32 m. Check the formula before
> changing the number.

You:

**Q7.4d** How is the ice cube's mass worked out?

> Density × volume: 917 kg/m³ × 0.3³ m³ ≈ 25 kg.

You:

**Q7.4e** What does `defaultCatalogue()` do the first time and after?

> Loads configs/objects.json into a function-local static on the first
> call (thread-safe initialisation since C++11) and returns it every time
> after.

You:

**Q7.4f** What does `"position": [x, z]` mean for a kind?

> Stand it on the floor: y is half its height. Three numbers are used as
> given (for turned or stacked objects).

You:

## P7.5 Random object sets

**Q7.5a** *Interview:* How can each run be different and still be
deterministic?

> Randomness is chosen once at the start (a fresh seed from
> `std::random_device`), printed, and everything after comes from that seed
> through a portable generator. The same seed reproduces the run exactly;
> recordings store it.

You:

**Q7.5b** Why does `std::random_device` never appear inside the simulation?

> Its numbers are unpredictable and unrepeatable; using them during a run
> would break determinism and replay. It only picks the seed.

You:

**Q7.5c** How is a kind chosen, and what stops the room filling with one
kind?

> Uniformly among the kinds not yet used `max_per_kind` times.

You:

**Q7.5d** What is rejection sampling, and what happens when the area is
too crowded?

> Try random positions until one is clear (up to 50 tries); an object that
> never finds room is skipped, so crowding gives fewer objects, never
> overlapping ones.

You:

**Q7.5e** Why does a recording now carry the object catalogue, and what
changed in the format?

> So a replay builds the same kinds even if configs/objects.json changes;
> the format became version 3 ("catalogue"), still reading 1 and 2.

You:

**Q7.5f** Why do the random kinds get resolved when the scenario is read,
not when the scene is built?

> The scenario then carries complete kinds (sizes, masses, textures), so
> building needs no catalogue and a typo in a kind's name fails at load,
> with its location.

You:

**Q7.5g** Why did the determinism check start passing `--seed 4242`?

> A fresh-seed scenario picks a different seed in each process; the
> cross-process comparison needs both to use the same one.

You:

## P7.6 Room

**Q7.6a** *Interview:* How do the floor's planks stay a metre long on an
8 m floor?

> The shader uses world-space texture coordinates: the pixel's world
> position divided by the tile size, on the plane the surface faces (x, z
> for floors). The texture repeats (GL_REPEAT), so planks tile every metre
> on any surface.

You:

**Q7.6b** Why are the window and rug drawn 5 mm (and 2 mm) off their
surfaces?

> Two surfaces at the same depth z-fight: the depth test picks either per
> pixel and it flickers. A small offset puts the decal clearly in front.

You:

**Q7.6c** Why are pictures and the rug decals (drawn only) while the
furniture is static boxes in the world?

> Furniture blocks the robot and objects, so it must be in the physics;
> a picture or a rug only changes the look, and adding them to the world
> would add contacts, hash entries and things to bump into for nothing.

You:

**Q7.6d** How is a piece of furniture turned to face the room?

> A turn about y by 0 (north wall), 180° (south), +90° (west) or −90°
> (east): a turn by a takes the box's front (+z) to (sin a, 0, cos a).

You:

**Q7.6e** What is the cutaway wall for?

> The camera looks in from the south; a full-height south wall would hide
> the room, so it's cut down (to 25 cm here).

You:

**Q7.6f** Why do repeating textures need a separate GPU copy from the
same picture used in an atlas?

> Wrap mode is part of the texture: atlases need clamping (cells mustn't
> borrow from neighbours), tiling needs repeat. The renderer caches the two
> under different keys.

You:

## P7.7 Robot model

**Q7.7a** *Interview:* How are the robot's parts kept attached to the
blade as it moves and turns?

> Each part is placed in the blade's own frame; at the end every part's
> world position is blade position + blade rotation × local position and
> its rotation is blade rotation × local rotation (a transform hierarchy).

You:

**Q7.7b** How is an arm box made to point from the shoulder to the hand?

> Its long axis is local +y; the turn taking +y to the direction d is
> about the axis +y × d by the angle atan2(|+y × d|, +y · d). The box is
> centred halfway and as long as the distance.

You:

**Q7.7c** Why is the robot drawn only, not part of the physics?

> The blade does the pushing; a robot of boxes in the physics would add
> contacts, change what the tests and replays measure, and could snag on
> rubble. Drawing it costs nothing in the simulation (it can visually pass
> through objects behind it when reversing).

You:

**Q7.7d** Why are the head and body boxes turned half round?

> Their texture's front picture is on the box's +z face, but the robot
> faces -z (the blade pushes towards -z).

You:

**Q7.7e** Why does the robot's visor look dark from the front?

> The light comes from +z and above; the front faces -z, so it only gets
> the ambient quarter. (An emissive visor would need a glow term in the
> shader.)

You:

**Q7.7f** Why is the robot opt-in (`"robot": true`) in the scenario?

> Older scenarios and their picture checks expect the plain yellow blade;
> making it opt-in changes nothing for them.

You:

## P7.8 Robot animation

**Q7.8a** *Interview:* Why is `v += (target - v) * 0.1` per frame a bug,
and what replaces it?

> It depends on the frame rate: more frames, faster approach. Use
> `v += (target - v) * (1 - exp(-rate * dt))`: the gap after t seconds is
> `exp(-rate * t)` whatever the frames (exponentials multiply).

You:

**Q7.8b** How does the walk cycle stay in step with the ground?

> The phase advances by π × speed ÷ step length × seconds (half a turn per
> 0.35 m step), so faster driving means faster steps; the stride grows with
> speed up to 1 m/s.

You:

**Q7.8c** How does the robot know it's pushing?

> A contact this frame between the blade and an object that isn't static.
> Walls don't count; a stuck push (no motion) still leans in.

You:

**Q7.8d** How does it tell forwards from reversing?

> The velocity's component along the blade's facing (its local −z turned
> by its rotation): negative means moving backwards, so it leans back.

You:

**Q7.8e** Why doesn't the animation affect replays or the hash?

> It's computed from the simulation's results and never read by the
> simulation; it lives in the app, like the trails.

You:

## P7.9 Pixel look

**Q7.9a** *Interview:* What is render-to-texture, and how does the pixel
look use it?

> Drawing into a framebuffer object (a colour texture and a depth buffer of
> our own) instead of the window. The scene is drawn into a small FBO
> (240 rows), then blitted to the window scaled up with nearest filtering.

You:

**Q7.9b** Why nearest filtering for the scale-up, not linear?

> Nearest copies each small pixel into a solid block, crisp edges; linear
> blends neighbours, giving a blurry picture instead of pixel art.

You:

**Q7.9c** Why draw the whole scene small instead of only using pixel-art
textures?

> Textures alone are resampled at every distance and angle, so pixel sizes
> vary and 3D edges stay smooth. Drawing small gives one pixel grid for
> everything.

You:

**Q7.9d** How is the low-resolution width chosen?

> Rows fixed (240); width = window width × 240 / window height, rounded,
> at least 1: the picture keeps the window's shape, so nothing stretches.

You:

**Q7.9e** Why is the panel drawn after the scale-up?

> So its text is drawn at full resolution and stays readable.

You:

**Q7.9f** How do the tests prove the picture is blocky without looking at
it?

> At 240 rows of 720, every 3 rows are one small row: colour changes
> between neighbouring rows must fall only on block lines (0% inside),
> while the full-resolution picture changes anywhere (~64%).

You:

## P7.10 Occupancy view

**Q7.10a** How is the grid turned into a picture, and which way up?

> One pixel per cell, coloured by state; column 0 (lowest x) on the left,
> row 0 (lowest z, north) as the top row, so it reads like a map seen from
> above.

You:

**Q7.10b** Where does the "before" map come from?

> The grid saves its whole map at the first update (the baseline) as
> `startCells`; `startAt` reads it. A reset clears it, and the next update
> becomes the new start.

You:

**Q7.10c** Why can green (cleared) appear only in "Now"?

> Cleared means blocked at the baseline but free now; at the baseline
> nothing has moved yet, so no cell can be cleared.

You:

**Q7.10d** *Interview:* How do robotics tools show an occupancy grid?

> As an image (one pixel per cell, colour or grey by state or probability)
> laid on the ground plane, e.g. RViz's Map display; we do the same in the
> panel and with squares on the floor.

You:

**Q7.10e** How does the test know the colours are the map's, not something
in the room?

> Debug lines and the panel's pictures aren't lit, so their pixels are the
> exact colours; it counts exact matches with the overlay on and off, and
> before and after the robot pushes.

You:

## P7.11 Blocked doorway

**Q7.11a** What does "cleared" measure, and why report "free" as well?

> Cleared: of the path's cells blocked at the start, the share free now.
> Free: of all its cells, the share with nothing on them now. Rubble pushed
> into the path from the side lowers free but not cleared, so both are
> needed.

You:

**Q7.11b** Why doesn't the robot count as blocking the path?

> It's the thing clearing it and can drive away; counting it would make the
> score depend on where it happens to stop.

You:

**Q7.11c** Why did the doorway drive need angled pushes?

> Straight in, the long pieces (plank, pipe) wedge across the 1.6 m gap
> against the walls and the 1.4 m blade stalls: about 60% free. Backing off
> and pushing in at an angle from each side turns them so they slide
> through, then the straight push clears it (100%).

You:

**Q7.11d** How is a drive in seconds turned into ticks?

> tick = round(seconds × steps per second): 1.2 s at 120 Hz is tick 144.
> Rounding (not truncating) keeps 1.2 × 120 = 143.99... from landing a tick
> early.

You:

**Q7.11e** *Interview:* How would you score a robot's clearing task in
simulation?

> Define the goal region; rasterize the world into an occupancy grid before
> and after; report free and cleared percentages, deterministic for a given
> seed and drive, so changes to the controller or physics show up as a
> number.

You:

## P7.12 Stack collapse

**Q7.12a** What counts as "moving", and why two limits?

> A free object faster than 5 cm/s or turning faster than 0.5 rad/s. A
> domino starting to tip turns quickly while its centre barely moves.

You:

**Q7.12b** Why the 0.5 s hold before calling it settled?

> A crate can pause on an edge and then fall: without a quiet period the
> count would end at the pause.

You:

**Q7.12c** Why not use the engines' sleep flags?

> Each engine decides sleep its own way; velocity thresholds give one
> definition, so the metric compares engines fairly.

You:

**Q7.12d** Why is the scenario on MuJoCo?

> Toppling needs rotation; the box engine never turns objects.

You:

**Q7.12e** Why does the drive stop instead of backing away?

> Backing away while the first domino leans on the blade dragged and flung
> it; stopping lets it fall away.

You:

**Q7.12f** *Interview:* Your benchmark's settling time changes from 4.8 s
to 4.1 s when you change one input slightly. Is that a bug?

> Not necessarily: contact-rich scenes are chaotic. Determinism means the
> same inputs give the same result, not that nearby inputs give nearby
> results. Report the exact scenario and inputs, and measure spread over
> perturbed runs.

You:

## P7.13 Narrow path

**Q7.13a** In the narrow path, "cleared" rose to 72% while "free" stayed
near 78%. What happened?

> The clutter was pushed along the corridor: it left its starting cells
> (cleared) but still sat in the corridor (not free).

You:

**Q7.13b** How do you spot a jam in the time series?

> A long flat stretch in both free and cleared while the robot is still
> driving forwards: here from 5.75 s, while the drive pushes until 8 s.

You:

**Q7.13c** Why compare each sample with the run's first sample, not the
previous one?

> A slow steady creep changes little between neighbours but a lot overall;
> comparing with the start of the run catches it.

You:

**Q7.13d** Why does "is a sample due?" allow a millionth of a second?

> A time kept as a running sum of 1/120 is 0.2499999... after 30 ticks, not
> 0.25; without the allowance each sample would slip a tick. (The world uses
> tick × timestep, a hair above, but the timeline shouldn't rely on that.)

You:

**Q7.13e** Why did the scenario drop planks and pipes?

> Up to 2 m long and turned at random, they never fit within the 1.4 m
> wide placement area, so the generator skipped them with a warning; a
> test now checks the scene builds with no warnings.

You:

**Q7.13f** *Interview:* Why log a metric over time instead of just the end
value?

> The end value hides how you got there: shifting vs clearing vs jamming
> look identical at the end but differ in the curve; time series also
> catch regressions in when things happen, not just whether.

You:

## P7.14 Scripted runs

**Q7.14a** Why does the window's run give exactly the headless numbers?

> The simulation steps fixed ticks whatever the frame rate, the script is
> indexed by tick, and the window stops at the same tick (run_seconds) and
> prints the same lines from the same function.

You:

**Q7.14b** Why is taking over permanent?

> The script was written for a world where it drove all along; handing it
> back after you moved things would replay moves that no longer make sense.

You:

**Q7.14c** How does the check show the drawn run matches the headless one?

> A screenshot run of the same length steps the same ticks with the same
> drive and prints the metric lines; they are compared line by line, with
> the state hash.

You:

**Q7.14d** Why stop the window's run at run_seconds rather than just
printing as it passes?

> The window steps several ticks a frame; capping the steps lands exactly
> on the final tick, so the report is taken at the same tick as headless.

You:

**Q7.14e** *Interview:* How do you make a demo reproducible?

> Deterministic simulation, fixed timestep, inputs as data indexed by tick,
> a fixed run length, and one code path that produces the metrics; check it
> by running twice in separate processes and comparing.

You:

## P7.15 Scenario metrics

**Q7.15a** Why count touching *pairs* rather than contacts?

> Engines report several contact points per pair (MuJoCo up to four for a
> box on the floor); pairs are what the graph and crowding mean.

You:

**Q7.15b** What is contact graph density, and what's an easier number to
picture?

> Links between free objects over n(n−1)/2 possible links. Links per object
> (2 × links ÷ n) is easier: about how many others each object touches.

You:

**Q7.15c** Why exclude the floor, walls and pusher from the graph?

> Every resting object touches the floor; counting it would make the graph
> say "everything is connected". The graph is about the pile itself.

You:

**Q7.15d** What does straight-line displacement miss?

> An object that went out and came back: it measures where things ended,
> not the path travelled.

You:

**Q7.15e** Why restart the measurements when a replay jumps?

> A jump isn't motion; carrying on would count the jump as movement or
> keep timing from a different point in the run.

You:

**Q7.15f** *Interview:* Which of these metrics would you put on a
dashboard to catch a physics regression, and why?

> Settling time and peak contact pairs (they change when contact handling
> changes), path cleared (task outcome), plus the state hash for exactness;
> compare against a stored baseline per scenario.

You:

## P7.16 Pipe and plank jam

**Q7.16a** What makes this a "stress scene" for a physics engine?

> Many long bodies stacked and touching at once (peak 34 pairs, 2.67 links
> per object), rolling pipes and tipping planks: many simultaneous,
> interdependent contacts for the solver.

You:

**Q7.16b** How did you show the gap causes the jam?

> A controlled change: the same heap and drive with only the gap widened
> to 4.2 m clears 97.7% of the approach instead of about 50%.

You:

**Q7.16c** Why is the heap listed by hand instead of generated?

> Rejection sampling places objects side by side, never on top of each
> other, and long turned pieces rarely fit: only 5–9 of 16 were placed.

You:

**Q7.16d** Why does the settle timer start at 0.01 s here?

> The stacked heap beds in as soon as the simulation starts; that motion is
> real and counted.

You:
