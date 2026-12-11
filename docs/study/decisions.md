# Design decisions

Each decision: what we chose, what else we could have done, and why. Interviewers
ask "why did you do it this way?" more than "what did you do?". The settled
technical defaults are in [PLAN.md](../PLAN.md#technical-decisions); this file
records the reasoning in a form you can say out loud.

## D1. CMake with FetchContent, dependencies pinned to a tag (Phase 0)

- **Chose:** CMake fetches GLFW 3.4, GLAD 2.0.8 and GLM 1.0.3 at configure time.
- **Alternatives:** install libraries system-wide (Homebrew, apt); vendor them
  into the repo; a package manager such as vcpkg or Conan.
- **Why:** anyone can build from a fresh clone with one command, and everyone
  gets the same library versions. Cost: the first configure needs internet and
  takes longer.

## D2. Fail early when a build tool is missing (P0.1)

- **Chose:** check for Python's `jinja2` during configure and stop with a clear
  message.
- **Alternatives:** let the GLAD step fail later during the build.
- **Why:** a configure-time error names the cause and the fix; a build-time
  error is a long Python traceback in the middle of compiler output.

## D3. Debug by default; warnings on our code only (P0.2)

- **Chose:** default `CMAKE_BUILD_TYPE` to Debug; `-Wall -Wextra` on our targets
  with `PRIVATE`.
- **Alternatives:** no default (no flags at all); warnings globally.
- **Why:** day-to-day work needs debug info. Warnings on dependencies would bury
  ours in noise we cannot fix. Release is used only for measurement.

## D4. Two targets: `rubblesim_core` without OpenGL, `rubblesim` app (P0.3)

- **Chose:** simulation, collision, replay and CPU export in a static library
  with no graphics dependency.
- **Alternatives:** one executable.
- **Why:** tests and headless benchmarks run without a window or GPU; the
  boundary also forces one-way data flow (simulation → renderer).

## D5. doctest through CTest for unit tests (P0.4)

- **Chose:** doctest v2.5.3, one test executable linking only `rubblesim_core`,
  registered with CTest.
- **Alternatives:** GoogleTest (heavier, more features such as mocks); Catch2
  (similar style, slower to compile); hand-written `assert` programs.
- **Why:** single header, fast to compile, readable `CHECK` output. Linking only
  the core proves the simulation runs without a GPU.

## D6. Shapes generated in code, one unit mesh per shape (P1.3)

- **Chose:** `makeBox()` (and later a cylinder) generates a unit-sized mesh; each
  object's `Transform` scales and places it.
- **Alternatives:** load models from files (OBJ via tinyobjloader); a separate
  mesh per object size.
- **Why:** RubbleSim only needs boxes and cylinders. Generated geometry needs no
  asset pipeline, is unit tested, and one shared mesh per shape keeps uploads
  and memory small and allows instancing later.

## D7. Model matrix is T·R·S, with Euler angles applied X, Y, Z (P1.4)

- **Chose:** `modelMatrix(const Transform &)`, a free function in the core,
  returning T·Rz·Ry·Rx·S for column vectors.
- **Alternatives:** quaternions for orientation; another Euler order; a member
  function; caching the matrix inside `Transform`.
- **Why:** T·R·S scales along the object's own axes and spins it in place. V1
  doesn't rotate bodies dynamically, so Euler angles are enough and easy to
  write in scenario files. Cost: gimbal lock, if rotation is added later. A
  cached matrix could go stale; computing it is cheap.

## D8. Camera is plain data in the core: position, target, up (P1.5)

- **Chose:** a `Camera` struct plus `viewMatrix` and `projectionMatrix`, which
  takes the framebuffer size as two integers.
- **Alternatives:** a camera class that stores yaw and pitch; reading the window
  size from GLFW inside the camera; storing cached matrices.
- **Why:** no OpenGL or GLFW, so it is unit tested without a window, and the
  fixed sensor camera in Phase 9 can reuse it with its own resolution.
  Position and target are easy to write in scenario files; the mouse controls
  (P1.7) can convert orbit angles to a position.

## D9. Check pictures with an offscreen `--screenshot` mode (P1.6)

- **Chose:** draw one frame into a framebuffer object, save it as PPM, and test a
  few pixels of it.
- **Alternatives:** look at the window by eye; capture the screen; compare whole
  images against a saved reference.
- **Why:** automatic, repeatable, and doesn't interrupt whoever is using the
  machine. A few chosen pixels survive small driver differences that would break
  an exact image comparison. PPM needs no library. Cost: the test needs a GPU
  (label `gpu`), and its expected pixels change when the scene does.

## D10. Orbit camera in the core, thin input layer in the app (P1.7)

- **Chose:** `OrbitCamera` stores target, distance, yaw and pitch and takes mouse
  movement as numbers; `app/Input` is the only class that asks GLFW for it.
- **Alternatives:** a free-flying (first-person) camera; a quaternion trackball;
  handling mouse callbacks directly in `Application`.
- **Why:** orbiting suits inspecting one arena and keeps the horizon level. The
  maths is unit tested without a window. Cost: it can't roll or look from exactly
  overhead, which a top-down preset will need to handle another way.

## D11. One directional light, Lambert plus ambient, in world space (P1.8)

- **Chose:** per-fragment diffuse plus constant ambient; the normal matrix is
  computed on the CPU, once per object.
- **Alternatives:** Blinn-Phong highlights, shadows, physically based materials;
  inverting the matrix in the vertex shader.
- **Why:** it is enough to read shapes and contacts clearly, which is what the
  simulation needs. Inverting per vertex repeats the same work. Cost: without
  shadows it is harder to see whether an object touches the floor.

## D12. Grid as real line geometry with its own shader (P1.9)

- **Chose:** generate the lines in the core and draw them with `GL_LINES`.
- **Alternatives:** one big floor quad whose fragment shader draws an
  anti-aliased, endless grid; a textured floor.
- **Why:** simplest, unit tested, and the line shader can be reused for the debug
  lines (bounds, contacts) later. Cost: one-pixel lines that look jagged, and a
  grid with a visible edge.

## D13. Renderer draws a plain list of items each frame (P1.11)

- **Chose:** `draw(const std::vector<DrawItem> &, const Camera &, width, height)`,
  with shapes named by an enum.
- **Alternatives:** objects that draw themselves (`object.draw()`); a scene graph
  with parent and child transforms; items that point to meshes.
- **Why:** the simulation stays free of OpenGL and data flows one way. A flat list
  is enough because rubble pieces aren't attached to each other. Cost: the list is
  walked every frame with one draw call per item; instancing can come later.

## D14. Objects are plain, trivially copyable structs (P2.1)

- **Chose:** `Object` with value fields only; other objects referred to by id;
  enforced by a `static_assert`.
- **Alternatives:** a class hierarchy (`Box`, `Cylinder` with virtual methods);
  objects holding pointers or containers.
- **Why:** snapshots, replay and hashing (Phase 6) can copy and compare bytes,
  and systems loop over arrays of objects quickly. Cost: per-object data that
  varies in size (contact lists) must live elsewhere, in the world.

## D15. One `World::step(command)` per fixed tick; state in `WorldState` (P2.2)

- **Chose:** a world that changes only in `step`, by 1/120 s, with all changing
  state in one copyable struct and objects processed in id order.
- **Alternatives:** step by frame time; let systems change objects directly;
  separate containers per system.
- **Why:** determinism (replays, bit-for-bit tests) and snapshots by copy. Cost:
  the frame loop must convert real time into whole ticks (P2.3), and copying
  state costs memory as worlds grow (keyframes are taken every 120 ticks, P6.6).

## D16. Accumulator with a cap of 8 steps per frame (P2.3)

- **Chose:** a `FixedStepClock` that banks frame time, runs whole 1/120 s steps,
  carries the remainder, and drops the backlog beyond 8 steps.
- **Alternatives:** variable timestep; one step per frame (speed tied to frame
  rate); no cap; render interpolation now.
- **Why:** fixed steps keep determinism; the cap avoids the spiral of death.
  Interpolation is not needed at 60 Hz and can be added later without touching
  the world.

## D17. An `InputSource` interface for commands (P2.5)

- **Chose:** a small virtual interface `commandFor(tick)`, with keyboard (app)
  and scripted (core) sources; replay joins in Phase 6.
- **Alternatives:** read GLFW keys inside the simulation; a `std::function`
  callback; an `std::variant` of source types.
- **Why:** the world sees only commands, keeping it testable and replayable. A
  virtual call per tick costs nothing measurable, and the interface is the most
  familiar form for readers and interviewers.

## D18. The pusher is a kinematic object with a velocity set each tick (P2.6)

- **Chose:** the blade is an ordinary `Object` marked kinematic (inverse mass 0);
  each step sets its velocity from the command, capped at `maxSpeed`, and points
  it the way it moves.
- **Alternatives:** a dynamic body driven by forces (more realistic, harder to
  control and tune); teleporting the blade to positions (no velocity for the
  solver to use); a separate non-object type.
- **Why:** predictable control, and in Phase 3 contacts can use its velocity to
  push debris. Turning is instant for now; a turn-rate limit can be added later.

## D19. The renderer reads a `FrameSnapshot` view, not a copy (P2.7)

- **Chose:** a small struct with the tick, simulated time, a
  `std::span<const Object>` into the world, and the pusher's id; taken once per
  frame after stepping.
- **Alternatives:** pass `const World&` around; copy the objects each frame
  (double buffering, needed for a separate render thread).
- **Why:** read-only by type and free. Simulation and rendering run one after
  the other on one thread, so a copy buys nothing yet; if they are ever split
  across threads, only this struct changes.

## D20. Scenarios in JSON, read with nlohmann/json, strict validation (P2.8)

- **Chose:** JSON files (comments allowed) parsed with nlohmann/json into a plain
  `Scenario` struct, then built into a world. Unknown keys, wrong types and out
  of range values are errors naming the JSON pointer.
- **Alternatives:** YAML or TOML (friendlier to write, but heavier or less
  common in C++); a hand-written parser; ignoring unknown keys.
- **Why:** JSON is the most widely known format and nlohmann/json the most
  common C++ library for it (header-only, easy to fetch). Strictness catches
  typos at load time. Angles are degrees in files, radians inside.

## D21. Our own SplitMix64 generator and float conversion (P2.9)

- **Chose:** SplitMix64 seeded from the scenario, floats from the top 24 bits,
  rules run in file order, rejection sampling with 50 tries and a warning.
- **Alternatives:** `std::mt19937` with standard distributions (not portable
  across standard libraries); PCG or xoshiro (also fine); grid-based placement
  (never fails but looks regular).
- **Why:** a seed must mean the same scene on every machine. SplitMix64 is tiny,
  fast and has published reference values to test against.

## D22. Dear ImGui for the control panel (P2.10)

- **Chose:** Dear ImGui with its GLFW and OpenGL 3 backends, built from source
  as a static library; default dark style for now (restyling can wait for the
  visual checkpoint after Phase 3).
- **Alternatives:** Qt (heavy, retained mode, takes over the main loop);
  nanogui or a hand-made overlay; text in the window title only.
- **Why:** the standard debug UI in engines and robotics tools, tiny to add,
  works with our existing loop and OpenGL context, and well known to
  interviewers. The panel reports actions; the app applies them.

## D23. No hidden padding in `Object` (P2.12)

- **Chose:** name the padding byte (`std::uint8_t reserved = 0`) and test that
  every byte of a default `Object` is set.
- **Alternatives:** reorder members (still leaves tail padding as the struct
  grows); `#pragma pack` (unaligned, slower, not portable); compare and hash
  member by member (correct but slower and easy to forget a field); zero the
  memory before constructing (fragile: every creation path must remember).
- **Why:** snapshots and hashes work on raw bytes (Phase 6), so every byte must
  be defined. The test catches any future member that adds padding.

## D24. AABBs as min/max corners; touching counts (P3.1)

- **Chose:** `Aabb { min, max }`; `overlaps` treats touching as overlapping
  (strict `<` for a gap); the AABB of a rotated box from the absolute values of
  the model matrix's 3x3 part; the union called `merge`.
- **Alternatives:** centre and half-extents (easier to move, same size);
  touching counts as apart (`<=`); transforming all 8 corners (same result,
  three times the work).
- **Why:** overlap tests and merges are by far the most frequent operations, and
  min/max makes both a handful of comparisons. Counting touching keeps resting
  contacts (a box on the floor) in the pair list, which avoids jitter. Box2D
  makes the same choice.

## D25. Semi-implicit Euler; floor as a plane; damping as division (P3.2)

- **Chose:** velocity first, then position (semi-implicit Euler); damping
  `v /= 1 + c·dt`; the ground is a plane at `floorHeight` handled after the
  move (lift, remove downward speed); physics settings live in `World` as
  setup, not in `WorldState`.
- **Alternatives:** explicit Euler (gains energy); Verlet or RK4 (more accurate
  per step, more work, awkward with collisions); exponential damping `e^(-c·dt)`
  (exact, but needs `exp` each step); the floor as an ordinary box in the
  contact solver.
- **Why:** semi-implicit Euler is the industry default for contact-heavy
  simulation: stable and cheap. Division damping can't overshoot. A floor plane
  is the simplest possible contact, keeps everything resting from the first
  tick, and matches P3.11's plan to keep the floor out of the grid.

## D26. Pairs need a dynamic object; brute force stays as the oracle (P3.3)

- **Chose:** `ObjectPair {first < second}` sorted by ids; a pair is kept only
  if at least one object is dynamic (not static, not kinematic); sleeping
  objects count. The O(n²) brute force stays in the code as the reference.
- **Alternatives:** keep all overlapping pairs and let the solver skip useless
  ones (wasted work, noisier pair counts); collision layers and masks (more
  general, not needed yet); delete the brute force once the hash exists.
- **Why:** infinite-mass pairs can never respond, so filtering early is free.
  A simple oracle is the cheapest way to prove the fast broadphase correct
  (P3.12).

## D27. Box contacts from the minimum push-out axis (P3.4)

- **Chose:** one contact per pair: normal along the axis with the smallest
  push-out distance (min of a.max - b.min and b.max - a.min), pointing from
  first to second; depth = that distance; point = centre of the overlap region;
  ties go to x before y before z and to +.
- **Alternatives:** normal from the largest component of the centres' offset
  (fails for long thin objects); overlap-region width as depth (wrong when one
  box spans the other); a manifold of up to 4 points per face contact (needed
  for rotation, not for V1).
- **Why:** the minimum translation vector is the standard answer for AABBs,
  costs a few subtractions, and pushing out by it provably separates the boxes
  (tested on 500 random pairs). One point is enough without rotation.

## D28. Sequential impulses with warm starting (P3.5)

- **Chose:** sequential impulses, 8 passes, accumulated normal impulse clamped
  at 0, contacts in sorted pair order, floor constraints first; restitution =
  the higher of the two, bounce only above 1 m/s; warm starting from last
  step's impulses (same pair and normal), with last step's contacts kept in
  `WorldState`.
- **Alternatives:** no warm starting (the plan's minimum: a 5-box stack sank
  702 mm in 10 s); more iterations instead (16 passes still sank 217 mm and
  cost twice as much); an exact LCP solve (slow, complex); averaging or
  multiplying restitution.
- **Why:** this is Box2D's design, well understood and robust. Warm starting is
  cheap (sorted lists merge in linear time) and is what makes stacks hold.
  Keeping the contacts in the state keeps snapshots and replays exact.

## D29. Position projection with 5 mm slop at 40% per step (P3.6)

- **Chose:** after the move, re-measure each contact and move positions
  directly by 40% of the overlap beyond a 5 mm slop, shared by inverse mass;
  floor lift last.
- **Alternatives:** Baumgarte velocity bias (adds energy, objects pop); split
  impulses (more code); full correction each step (piles vibrate); no slop
  (resting contacts jitter).
- **Why:** projection adds no energy, which the "no speed added" test checks,
  and is a few lines. 5 mm matches Box2D's linear slop.

## D30. Coulomb friction circle, sqrt mixing, floor μ 0.5 (P3.7)

- **Chose:** a tangential friction impulse per contact and per floor contact,
  clamped by vector length to μ × normal impulse, warm-started; μ of a pair =
  sqrt(μ_a μ_b); the floor's μ is a setting (0.5); one μ for sticking and
  sliding.
- **Alternatives:** friction box (per-axis clamp); separate static and kinetic
  coefficients; averaging coefficients; a viscous model (force ∝ speed).
- **Why:** Coulomb is the standard, testable against textbook results
  (stopping distance, slope angle). The circle treats all directions alike.
  One μ keeps scenario files simple.

## D31. The pusher is blocked by walls and pinned objects (P3.8)

- **Chose:** before solving, remove the part of the pusher's velocity that
  drives into a static object it touches, or into an object whose chain of
  contacts in that direction ends at a static one (breadth-first search);
  after moving, back it straight out of any static object.
- **Alternatives:** let it pass through walls (the old behaviour); a motor
  force limit, stalling when the solver's impulses exceed it (needs a
  re-solve and tuning); treat the pusher as a very heavy dynamic body
  (it could then be pushed back, and stacks would squash under it).
- **Why:** robots don't drive through walls, and squeezing crates through
  walls breaks every later metric. Blocking is deterministic, cheap and keeps
  the pusher purely command-driven elsewhere.

## D32. Per-object sleeping with speed and support checks (P3.9)

- **Chose:** each object sleeps after 0.5 s slower than 0.05 m/s; it wakes on
  contact with an awake object (or the pusher) moving faster than 0.05 m/s, or
  when nothing holds it up. Contacts are found before gravity, so resting
  neighbours don't wake each other.
- **Alternatives:** island sleeping (Box2D, PhysX: groups of touching objects
  sleep and wake together, needs the contact graph); energy thresholds
  (kinetic energy instead of speed); no sleeping.
- **Why:** per-object rules are simple, testable and deterministic, and give
  the visible results the plan asks for: settled piles freeze exactly and
  wake when hit. Islands can come later; Phase 5 builds the contact graph.

## D33. Tipping stands in as a sideways slide (P3.10)

- **Chose:** an awake object off the floor whose centre isn't above the
  rectangle around its support overlaps is moved sideways at 0.5 m/s, away
  from that rectangle, until it slides off and falls. It is kept awake while
  this happens and isn't moved into neighbours at its side.
- **Alternatives:** full rigid-body rotation (angular velocity, inertia,
  corner contacts); adding a sideways velocity (friction cancels it); leaving
  boxes balanced on edges.
- **Why:** rotation is out of scope for V1, but boxes balanced on their
  edges look wrong and would make piles unrealistically tall. A position
  nudge is simple, deterministic and always gets the box off.
- **Update (2026-12-04):** still true for the box engine; scenes that need
  rotation now use MuJoCo (D38).

## D34. Sorted-entry spatial hash with packed keys (P3.11)

- **Chose:** a uniform grid of 1 m cells (per scenario); cell coordinates
  packed into 64-bit keys (21 bits each, clamped); (key, id) entries sorted
  each step; pairs compared within each cell's run; objects over 64 cells
  (the floor slab) checked directly; pairs sorted and de-duplicated. The
  world's broadphase is now the grid; the brute force is the test reference.
- **Alternatives:** `std::unordered_map` from cell to list (allocation, order
  depends on the implementation); a fixed hash table with Teschner's primes
  (collisions, self-pairs to guard against); sweep and prune; a dynamic AABB
  tree (Box2D); an octree.
- **Why:** RubbleSim rebuilds from scratch every step with many similar-sized
  objects, the grid's best case. Sorting keeps it deterministic and simple.
  Measured 47× faster than brute force at 4,000 objects (0.8 ms vs 39 ms).

## D35. Differential tests against the brute force (P3.12)

- **Chose:** keep `bruteForcePairs` as the reference and require the grid's
  pairs to be identical (same pairs, same order) on 300 seeded random scenes
  × 4 cell sizes, 100 cell-edge scenes × 4 cell sizes, 15 generated doorway
  scenes simulated with a random drive, and the world's own contacts step by
  step.
- **Alternatives:** only hand-written cases (miss combinations); comparing
  pair counts (would miss swapped pairs); property tests without a reference
  (weaker: "every reported pair overlaps" doesn't catch missing pairs).
- **Why:** the brute force is simple enough to trust by reading. Identical
  output is the strongest check, and seeds make every failure reproducible.

## D36. Contact records derived from the solved contacts (P3.13)

- **Chose:** each `Contact` also keeps the relative velocity when it was found;
  `World::contactRecords()` copies the last step's solved contacts into
  `ContactRecord`s (tick, pair, point, normal, relative velocity, strength =
  normal impulse). Nothing new is stored in the world state. Pairs of
  sleeping objects keep reporting the impulse they had when they fell asleep.
  Floor contacts are not included (the floor isn't an object).
- **Alternatives:** a running log of every contact ever (unbounded memory;
  exports in Phase 9 can append records each step); strength as penetration
  depth (not physical, depends on correction) or as closing speed (ignores
  mass and resting load); force instead of impulse (needs a divide, and the
  solver works in impulses).
- **Why:** records are a view of data the solver already has, so they can't
  disagree with the simulation, and copies stay valid after the world moves
  on.

## D37. Phase 3 acceptance thresholds; rotation stays out for now (P3.14)

- **Chose:** stacks must be still (under 0.01 m/s after 1 s, zero drift,
  sinking within the slop, asleep) for mass ratios up to 10:1; a hit stack
  must come down at least a crate and settle; pushed scenes must settle within
  5 s; loose objects and the pusher must stay inside the walls, above the floor
  and finite on every tick. Larger mass ratios and tall towers riding along
  when pushed are recorded as known limits, not fixed.
- **Alternatives:** more solver iterations or shock propagation for mass
  ratios; rotation (angular velocity, inertia, corner contacts) so towers
  tip; a stronger support heuristic.
- **Why:** the plan's risk table says to tune the heuristic and layouts before
  considering rotation. The limits are measured and visible, and the visual
  checkpoint after Phase 3 is where the learner decides whether collapse looks
  convincing enough.
- **Update (2026-12-04):** still true for the box engine; scenes that need
  rotation now use MuJoCo (D38).

## D38. MuJoCo as a second physics engine (Phase 4, decided 2026-12-04)

- **Chose:** add MuJoCo 4.1.0 behind a `PhysicsBackend` interface as the main
  engine for the product; keep Phase 3's box engine as the simple, fully
  understood reference. Each scenario picks one. Build MuJoCo scenes in code
  (`mjSpec`) from our JSON; no MJCF files. The pusher becomes a mocap body.
  The new phase goes before debug visualization, so overlays are built once
  for both engines; later phases were renumbered by one.
- **Alternatives:** write rotation and real shapes ourselves (30–40 h, the
  best interview story but delays the project's real goals); replace our
  engine with a library outright (loses "I wrote the solver"); Jolt Physics
  (game-engine standard, deterministic across platforms by design) or Bullet
  or PhysX; leave rotation out (towers can't tip, balls can't roll).
- **Why:** the learner's vision needs objects that behave by shape, and
  MuJoCo provides it; it is the robotics standard and appears in job
  descriptions. The P4.1 trial confirmed it builds here in under 2 minutes,
  matches a textbook rolling result, topples towers, repeats bit for bit and
  runs 250 objects well inside the step budget with sleep on. Keeping both
  engines gives two interview stories and a comparison (P4.11).

## D39. How MuJoCo joins the build (P4.2)

- **Chose:** FetchContent from the 4.1.0 release archive pinned by SHA-256;
  library only (no examples, viewer, tests); shared, as MuJoCo requires;
  linked PRIVATE into `rubblesim_core`; compiled with -O2 even in Debug;
  `BUILD_SHARED_LIBS` set OFF explicitly for everything else.
- **Alternatives:** a git tag (movable, slower to clone); a system install
  through Homebrew or a prebuilt release (not reproducible from the repo, and
  different on every machine); building MuJoCo static (not supported by its
  CMake outside WebAssembly); leaving it unoptimised in Debug (slow tests for
  no debugging benefit).
- **Why:** the same reasons as every other dependency (reproducible, one
  command builds everything), plus keeping MuJoCo out of our headers so both
  engines stay behind one interface.

## D40. A virtual PhysicsBackend owned by the World (P4.3)

- **Chose:** an abstract `PhysicsBackend` (engine, step, clone) owned by the
  World through `unique_ptr`, made by a factory from `PhysicsSettings::engine`;
  the World keeps pusher driving, command recording and tick counting; engines
  read and write the shared `WorldState`. Phase 3's step moved unchanged into
  `BoxBackend`.
- **Alternatives:** `std::variant` of engines (no heap, copyable, but a closed
  set visible to every user); a template parameter `World<Engine>` (fastest,
  but fixed at compile time and spreads templates through the program);
  branches on the engine inside World (simple for two, but World fills with
  engine details); engines owning their own state (each would need its own
  snapshot, replay and export code).
- **Why:** the engine comes from a scenario file at run time; one virtual call
  per step costs nothing measurable; MuJoCo stays out of every header but its
  backend; and one `WorldState` means snapshots, replay, debug views and
  exports are written once for both engines.

## D41. Orientation as a quaternion in the world state (P4.4)

- **Chose:** `Transform::rotation` is a `glm::quat`; `Object` gains
  `angularVelocity` (rad/s, world axes); scenario files keep angles in degrees,
  converted once with `rotationFromEulerRadians` (X, then Y, then Z, matching
  the old order); the pusher keeps its heading as a number in `Pusher`; the box
  engine never writes rotation and zeroes angular velocity each step.
- **Alternatives:** keep three angles (gimbal lock, conversions to and from
  MuJoCo every step, slow to combine); a 3×3 rotation matrix (9 numbers,
  drifts away from a pure rotation and is hard to repair); keep rotation only
  inside the MuJoCo backend (snapshots, replay and drawing would miss it);
  rely on GLM's implicit vec3-to-quaternion constructor (works, but hides the
  angle order).
- **Why:** MuJoCo stores quaternions, so the backend can copy them; the state
  must hold everything that changes; and four floats keep `Object` plain data
  with no padding. Cost: the physics output differs from before in the last
  bit for objects that start turned (measured: at most 2.4e-7).

## D42. Shapes by full size, material by mass or density (P4.5)

- **Chose:** sphere and capsule join box and cylinder; every shape is described
  by its full size along x, y and z (round shapes round across x and z, a
  capsule's length including its ends), checked when the file is read; each
  object has a mass *or* a density, friction, rolling friction (metres) and
  restitution. MuJoCo's own conventions (half-sizes, radius and half-length)
  are converted in its backend.
- **Alternatives:** shape-specific fields such as `"radius"` and `"length"`
  (clearer per shape, but two ways to describe sizes, and the generator,
  bounds and renderer all work from the scale); named material presets
  (`"material": "wood"`: convenient, but a second place for the same numbers;
  easy to add later on top of these fields); always a density (wrong for
  hollow objects).
- **Why:** one size convention keeps bounds, drawing and the box engine
  working unchanged for the new shapes; validating at the boundary means the
  engines can trust their input.

## D43. Build the MuJoCo model in code from the world state (P4.6)

- **Chose:** `buildMujocoModel(state, settings, timestep)` makes an `mjSpec`
  in code: an endless ground plane, statics as world geoms, free objects as
  free-joint bodies with priority 1, the pusher as a mocap body; one axis
  change (a quarter turn about x) and one size conversion; MuJoCo objects
  owned by `unique_ptr` with custom deleters; bodies named `object<id>` and
  bound back to object ids.
- **Alternatives:** write MJCF XML text and parse it (readable, but a second
  format to generate and escape); build from the scenario (the backend only
  sees the state); convert axes by running MuJoCo with y-up gravity
  (MuJoCo's planes, capsules and viewer all assume z-up); leave friction to
  MuJoCo's maximum rule (every object grips like the ground).
- **Why:** one function holds every MuJoCo convention; the rest of the
  program never sees MuJoCo's types; the spec can still be saved as MJCF for
  debugging.
- **Update (P4.7):** the pusher is a motor-driven body, not a mocap body
  (D45).

## D44. MuJoCo contacts stay critically damped; bounce is box-engine only (P4.6)

- **Chose:** MuJoCo's default contact (time constant 0.02 s, damping ratio 1),
  whatever the object's restitution.
- **Alternatives:** damping ratio from the spring formula (unstable at
  120 Hz: from restitution 0.5 up, the ball comes back faster than it fell,
  50× at 0.9); substeps of 4–8 per tick
  (close up to restitution 0.7, still unstable at 0.9, 4–8× the cost, and
  about 0.12 bounce at restitution 0); MuJoCo's direct stiffness/damping form or tuned
  `solimp` (more parameters to calibrate per material).
- **Why:** the shape behaviours we want (rolling, stacking, toppling) don't
  need bounce, and stability matters more. Revisit with the stepping rate in
  P4.7 or P4.10 if a bouncing ball is wanted.

## D45. The MuJoCo pusher is a body driven by force-limited motors (P4.7)

- **Chose:** a 500 kg blade with slide, slide and hinge joints (no vertical
  joint); velocity servos on the slides (response 0.02 s, at most 2 g),
  a critically damped position servo on the hinge; never sleeps; contact
  groups keep it off the ground. Replaces the mocap body of D43.
- **Alternatives:** a mocap body (drives through walls: no contacts between
  world-fixed bodies); a free body welded to a mocap target (reached 1.7 of
  2 m/s, weld damping); setting the blade's velocity directly every step (no
  force limit: pinned crates get crushed into walls); the box engine's
  blocking rules ported to MuJoCo (a second set of special cases).
- **Why:** force-limited motors are how real robots behave and how MuJoCo
  users drive robots; walls and pinned crates need no special rules.

## D46. Four MuJoCo steps per tick, implicitfast integrator (P4.7)

- **Chose:** MuJoCo steps at 1/480 s (4 per 120 Hz tick) with
  `mjINT_IMPLICITFAST`; the backend throws if MuJoCo reports instability.
- **Alternatives:** one step per tick (18 of 90 random drives threw objects
  over walls; with Euler, 2 of 20 blew up); a lighter blade with 2 substeps
  (also 0 of 90, but a 100 kg blade is pushed around by crates); RK4 (stable
  but 4× the force evaluations).
- **Why:** measured: 0 failures in 90 drives, about 40 µs a tick; 480 Hz is
  near MuJoCo's own 500 Hz default. Revisit D44 (bounce) with it: at 480 Hz,
  bounce up to restitution 0.7 was close to asked.

## D47. MuJoCo contacts and sleep, reported the box engine's way (P4.8)

- **Chose:** one `Contact` per pair per tick: impulses summed over MuJoCo's
  points and substeps, push-weighted point and normal, relative velocity from
  before the step, ground contacts left out. Pairs MuJoCo has put to sleep
  keep their last contact. `isSleeping` is computed with the box engine's
  rule on MuJoCo's velocities, as a report only.
- **Alternatives:** one record per MuJoCo point (4 per resting crate, varies
  with shape; downstream would double count); copying MuJoCo's sleep state
  (settles far sooner, metric not comparable); asking MuJoCo to collide
  sleeping bodies anyway (costs what sleeping saves).
- **Why:** records and settling time mean the same thing on both engines, so
  the Phase 8 comparison is fair and the debug views need no engine checks.

## D48. Capsules drawn as a cylinder and two balls (P4.9)

- **Chose:** `drawParts` splits a capsule into a cylinder (the straight part)
  and two balls, each with its own transform; meshes stay unit-sized and
  shared. The sphere is a UV sphere (32 × 16).
- **Alternatives:** one stretched capsule mesh (ends become ovals); a mesh
  per capsule proportion, cached (one draw each, a mesh per size); a capsule
  shader that ray-traces the shape (exact, but far beyond this project's
  graphics so far); an icosphere for the ball (more even triangles, no
  simple grid).
- **Why:** exact shapes from three shared meshes, and the split is plain code
  that can be unit tested.

## D49. Engine comparison method (P4.11)

- **Chose:** the tower and the doorway (5 seeds), the demo's first three
  legs then stop, 30 s; settling from the first hit with RubbleSim's own
  sleep rule; results in the lesson, a test that pins the headline
  difference (tower height) and that both engines settle.
- **Alternatives:** the full demo drive (MuJoCo's stalled blade keeps
  stirring the pile); one run per scene (chaos makes single runs
  misleading); a comparison tool in the build now (Phase 7's scenario
  metrics, P7.7, will do this properly).
- **Why:** like-for-like definitions and several seeds; the experiment
  program is kept with the demos to rerun.

## D50. Debug lines: one batched buffer, drawn in the scene (P5.1)

- **Chose:** a GL-free `DebugLines` collector (immediate mode, refilled each
  frame) and a grow-only dynamic GPU buffer drawn with one `GL_LINES` call,
  after the scene, with the depth test on; 1-pixel lines.
- **Alternatives:** a draw call per line (slow past a few hundred); no
  depth test, always on top (front and back hard to tell; may be added as
  an option for contacts inside objects); thick lines as camera-facing
  quads (readable, but more code; macOS allows only 1-pixel `GL_LINES`);
  Dear ImGui's draw lists (2D only).
- **Why:** simple, one draw call, unit-testable collector; the scene's
  depth makes overlays easy to read.

## D51. Bounds come from the engine; debug lines are nudged forward (P5.2)

- **Chose:** `PhysicsBackend::boundsOf` decides an object's bounds: the box
  engine keeps the AABB of the turned box (its collision shape); MuJoCo
  uses the shape's tight AABB (`aabbOfShape`). The debug line shader moves
  each end 0.3% towards the camera to beat z-fighting.
- **Alternatives:** one bounds rule for both (wrong for one of them);
  drawing the overlay from the shape regardless of the engine (would show
  something the engine doesn't use); inflating drawn boxes by a centimetre
  (shifts them visibly up close; doesn't help other overlays); a constant
  depth offset in clip space (grows with distance, unevenly).
- **Why:** the overlay shows what the engine actually uses; the nudge fixes
  every overlay at once without moving anything on screen.

## D52. Contacts drawn on top, arrows scaled by the square root (P5.3)

- **Chose:** debug lines get two layers, depth-tested scene and on-top (drawn
  last, depth test off); contacts go on top as a white cross and an orange
  normal arrow `0.05 + 0.1·sqrt(impulse)` m long, capped at 1 m. The
  renderer reads the contacts through `FrameSnapshot::contacts`, a const
  span over the world's own list.
- **Alternatives:** contacts in the scene layer (hidden inside the crates
  they belong to); everything on top (front and back hard to tell, D50);
  linear arrow length (resting contacts vanish or crashes fill the screen);
  log scale (needs a floor near zero, harder to read off); a fixed length
  (loses how hard things press); copying contacts into the snapshot (a
  copy every frame for nothing).
- **Why:** contacts are inside objects by nature, while bounds read better
  with depth; the square root keeps resting and impact contacts both
  readable; the span keeps the renderer read-only at no cost.

## D53. Velocity arrows: half a second of travel, awake bodies only (P5.4)

- **Chose:** a cyan arrow from the centre of each awake movable object (and
  the pusher), linear length = speed × 0.5 s, none under 1 cm/s, drawn on
  top.
- **Alternatives:** square-root length like contacts (loses the physical
  meaning; speeds don't span enough range to need it); a fixed length with
  colour for speed (harder to read); arrows on sleeping objects (always
  zero); from the bounds' surface instead of the centre (moves around as
  objects turn).
- **Why:** the tip is a real prediction ("here in half a second"), easy to
  check against what happens next; skipping slow objects avoids clutter and
  a division by zero.

## D54. Grid cells: recorded by the grid, offered through the engine (P5.5)

- **Chose:** the spatial hash records each occupied cell and its object
  count as it walks its sorted runs; `PhysicsBackend::broadphaseGrid()`
  returns it (nullptr by default; only the box engine overrides); the
  snapshot carries a span of cells and the cell size; drawn in the scene
  layer, yellow for cells with two or more objects, dim for one.
- **Alternatives:** recompute the cells in the renderer from the objects
  (could drift from what the engine did, e.g. large objects or a different
  size); `dynamic_cast<BoxBackend*>` in the world (couples it to one
  engine); expose the whole `SpatialHash` in the snapshot (more than the
  view needs); draw on top (an unreadable tangle).
- **Why:** shows exactly what the engine did, at the cost of one vector
  push per occupied cell into reused memory.

## D55. Contact graph: links through the contact point, islands by union-find (P5.6)

- **Chose:** a lavender link per contact from each loose object's centre to
  the contact point (none from static objects), on top; touching groups
  computed each frame by union-find over contacts between loose objects
  (not static, not the pusher), numbered by lowest id; the panel shows the
  count, the largest group, and a clipped scrolling table of contacts.
- **Alternatives:** a straight centre-to-centre line (crosses the arena for
  walls, misses where they touch); colouring objects by island (clashes with
  the state colours); a breadth-first graph walk for islands (same result,
  needs adjacency lists); islands inside the engine (not needed yet; the
  box engine sleeps per object, MuJoCo has its own); a plain text list (slow
  and unreadable past a few dozen).
- **Why:** shows exactly what touches what and the pile structure engines
  care about, cheaply, without touching the simulation.

## D56. Object ids: CPU projection, drawn by ImGui (P5.7)

- **Chose:** project each object's bounds-top point on the CPU
  (`projectToScreen`, core, unit tested) and draw its id with ImGui's
  background draw list, on a dark box, in the state colour, far to near.
- **Alternatives:** a bitmap-font text renderer in OpenGL (depth-tested,
  but more code for a debug feature); signed-distance-field text (crisp at
  any size; far more work); ids only in the panel (no link to the picture);
  labels at the centre (hide the object).
- **Why:** ImGui already draws text; projection is a few lines and is the
  interview-relevant part; labels only exist where ImGui runs (live app,
  `--panel` screenshots), which is where they are needed.

## D57. Trails: an app-side, tick-sampled window (P5.8)

- **Chose:** `TrajectoryTrails`, owned by the app, records each awake
  movable object's centre every 4 ticks for 2 s in a per-object deque,
  clears when the tick goes backwards; drawn as fading segments in the
  scene layer.
- **Alternatives:** history inside the world state (bloats snapshots and
  copies for a view feature); sampling every frame (depends on frame rate);
  every tick (4 times the memory, no visible gain); a ring buffer (no
  allocations, more code; not needed at this size); drawing on top (paths
  behind objects confuse depth).
- **Why:** keeps the simulation state minimal and the view consistent at any
  frame rate, with bounded memory.

## D58. Overlay switches: one table, three ways in (P5.9)

- **Chose:** an `Overlay` enum and a table (name, title, number key,
  starting state) in core; `OverlaySettings` owned by the app; switched by
  keys 1 to 8, panel checkboxes (reported as actions) and `--show` /
  `--hide`; off overlays aren't built. Grid cells start off.
- **Alternatives:** a bool per overlay scattered through the app (keys,
  panel and flags drift apart); a bitmask (compact but harder to read);
  saving the choice between runs (not needed yet); all on at start (the
  grid hides everything).
- **Why:** one place to add an overlay; tests can pick exactly the layers
  they check.

## D59. Timing: scoped timers, engine-reported phases, a ring of frames (P5.10)

- **Chose:** an RAII `ScopedTimer` (steady_clock, adds to a total); the box
  engine times its own broadphase and contact phases each step and reports
  them through `PhysicsBackend::lastStepTimings()` (nothing on MuJoCo); the
  app times the whole step and the render, and keeps the last 240 frames of
  each in a `FrameTimeHistory` ring buffer; the panel shows a frame-time
  graph, average and worst per section, and the candidate and contact
  counts.
- **Alternatives:** a global profiler with named zones (Tracy, Optick, or a
  hand-made one; more power, but a dependency or more code than one panel
  needs); a sampling profiler only (finds hot spots, but not always-on);
  timing from outside the engine (can't see inside a step); GPU timer
  queries (the right tool for GPU cost; deferred until rendering costs
  matter, Phase 10); percentiles (worst is enough for 240 frames).
- **Why:** the numbers that matter for this simulation, always on, at a
  cost of a few clock reads per step; timings are write-only so determinism
  is untouched.

## D60. State hash: FNV-1a over the exact bits of the changing state (P6.1)

- **Chose:** 64-bit FNV-1a; numbers fed least significant byte first by
  shifts; floats as their IEEE 754 bits (`std::bit_cast`); field by field:
  tick, last command, object count, each object's id, position, rotation,
  velocity, spin, sleep flag and rest timer, the pusher's id and heading,
  and each contact's pair and impulses (warm-start state), counts first.
  Pinned by a known-state value checked against an independent Python
  version.
- **Alternatives:** `std::hash` (unspecified, differs between libraries);
  xxHash/wyhash (faster on large data; a dependency or more code, not
  needed at our sizes); CRC-32 (too few bits); SHA-256 (protects against
  attackers we don't have, slower); hashing raw struct bytes (padding,
  layout, constants); rounding floats first (hides the differences that
  grow); including constants and bounds (cost, no new information).
- **Why:** exact, portable across machines, short enough to explain line by
  line, and fast enough to run every tick.

## D61. Determinism check: two builds side by side, plus two processes (P6.2)

- **Chose:** `compareRuns` steps two separately built worlds with one
  precomputed command list, comparing state hashes at tick 0 and after
  every step, and on the first mismatch reports the tick and the first
  differing field (hash order, both values at 9 digits). `--check-determinism`
  runs it from the command line; `check_determinism.py` runs it on every
  example scenario and also compares two separate `--headless` processes.
- **Alternatives:** comparing only the final hash (says *that*, not
  *where*); storing every state and diffing afterwards (memory); binary
  search over ticks with snapshots (needs keyframes, P6.6; not needed while
  side-by-side stepping is cheap); in-process only (misses address- and
  allocator-dependent bugs).
- **Why:** the first differing tick and field is what you need to start
  debugging, and the cross-process run covers what one process can hide.

## D62. Recordings: inputs, run-length encoded, in versioned JSON (P6.3)

- **Chose:** a JSON file with format name and version; program and build
  kind; the scenario JSON embedded; the seed used; engine; timestep; the
  initial state hash and each object's start (position, rotation,
  velocity); the commands as `[x, z, ticks]` runs. Floats as the shortest
  round-trip decimal of the widened double. One field per line, one object
  or command per line. Recorded in `timedStep`; reset restarts it; written
  when the run ends.
- **Alternatives:** recording states (much bigger; doesn't need
  determinism, but we have it); a binary format (smaller and faster, but
  unreadable and needs its own tools; JSON is small enough at a few KB);
  storing the scenario's path (breaks when the file changes); hex floats
  (exact but unreadable); writing as the run goes (survives a crash; not
  needed yet); recording every reset as one file (more complex for little
  gain).
- **Why:** tiny files that a person can read and diff, exact floats, and
  enough setup information for the player to rebuild the run or say why
  it can't.

## D63. Playback: a replay is just another input source (P6.4)

- **Chose:** `ReplayInput` (an `InputSource`) answers each tick's command
  by binary search over run ends, idle after the end; the app builds the
  scene from the recording's embedded scenario and seed, warns (does not
  refuse) when the start, timestep, build kind or version differ, and
  pauses at the end in the window. `--replay` works with the window,
  `--headless` (to the end by default), `--screenshot`, `--record` and
  `--check-determinism`.
- **Alternatives:** a separate replay mode with its own loop (duplicated
  code that drifts); expanding the commands into one per tick (simple but
  memory grows with length; lookups no faster than they need to be);
  refusing to play a mismatched start (stricter, but the run is still
  worth watching; the warning names the object); running on after the end
  (the world would no longer be the recorded run).
- **Why:** reuses the whole app unchanged, and any tick can be looked up
  directly, which scrubbing (P6.7) needs.

## D64. Replay verification: checkpoints every 60 ticks, format version 2 (P6.5)

- **Chose:** the recorder stores the state hash after every 60th tick and
  after the last; the player compares on those ticks, warns once at the
  first mismatch (tick and both hashes), shows "matches" / "DIFFERS from
  tick N" in the panel, and a headless replay exits with 1 on a mismatch.
  The format went to version 2; version 1 files still load.
- **Alternatives:** a hash every tick (exact tick, but cost and file size);
  only a final hash (says something broke, not when); full keyframes in
  the file (much bigger; P6.6 keeps keyframes in memory instead); refusing
  to play once it mismatches (the run is still worth seeing).
- **Why:** a mismatch is caught within half a second of play for a few
  hundred bytes per minute of recording, and CI can fail on it.

## D65. Keyframes: whole-World copies every 120 ticks, in a map (P6.6)

- **Chose:** `KeyframeStore` keeps a copy of the `World` (state plus cloned
  engine) at every multiple of 120 ticks, tick 0 included, in a
  `std::map` by tick; `latestAtOrBefore` by `upper_bound` and a step back.
  Captured during replays only, kept across resets (the same run).
- **Alternatives:** `WorldState` only (not bit-exact on MuJoCo, measured);
  saving MuJoCo's `mjData` separately through a new backend interface (more
  code for what `World`'s copy already does); a sorted vector (faster
  search, awkward out-of-order inserts); keyframes on disk (unbounded
  replays; not needed yet); a memory cap with thinning (needed for very long
  MuJoCo replays: ~340 KB per keyframe).
- **Why:** exact on both engines with no new interfaces; at most 119 ticks to
  re-simulate for any jump; settles the Phase 4 question of restoring
  MuJoCo snapshots.

## D66. Seeking: from the nearer of the keyframe or the current world (P6.7)

- **Chose:** `seekTo(world, tick, keyframes, commands)` starts from the
  current world when it is between the latest keyframe at or before the
  target and the target, else from a copy of that keyframe; steps forwards
  with the replay's commands, capturing keyframes; throws if no keyframe
  exists (tick 0 must be captured). The verifier counts distinct
  checkpoints.
- **Alternatives:** always restore the keyframe (simple, but small forward
  steps redo up to 119 ticks); always replay from tick 0 (no memory, but
  cost grows with the tick: 70 ms at tick 600 here, seconds in long runs);
  stepping *backwards* by inverting physics (impossible in general:
  collisions and friction lose information).
- **Why:** bounded cost for any jump, cheap small steps, and exactness
  inherited from whole-World keyframes and determinism.

## D67. Replay controls: a timeline slider, jump buttons and keys (P6.8)

- **Chose:** a "Replay" panel section (only while replaying) with a slider
  over 0 to the recording's length, buttons |< −1s −1 +1 +1s >|, the
  checkpoint and keyframe status; keys Left/Right (a tick; a second with
  Shift; repeating when held), Home/End. All go through `scrubTarget`
  (pure, clamped) and `seekReplay` → `seekTo`. Pause, step, cameras and
  overlays work as in live mode. `--seek TICK` reaches the same path
  headless and in screenshots. The Timing section starts closed during
  replays so the panel fits.
- **Alternatives:** a separate replay window or mode (duplicated UI);
  playback speed control (useful, not asked for yet); scrubbing that
  pauses automatically (video players don't; kept the current state).
- **Why:** every control funnels into one tested seek function; the UI
  itself is thin and checked by picture.

## D68. Scrubbing is tested as a property against a straight-play oracle (P6.9)

- **Chose:** a seeded random walk of jumps (300 on the box doorway, 60 each
  on MuJoCo's doorway and shapes scenes, 60 for each keyframe spacing of 1,
  7, 120 and 1000), each landing compared with the hash a single straight
  play kept for every tick; plus a "done when" test (play, scrub back and
  forth, play on: every checkpoint matches) and a contacts comparison; and
  20 jumps through the app's `--seek`.
- **Alternatives:** more hand-picked examples (miss combinations);
  exhaustive jumps between every pair of ticks (360,000 seeks for 600
  ticks: too slow); a property-testing library with shrinking (RapidCheck;
  a dependency for little gain here).
- **Why:** many paths at a few seconds' cost, an oracle independent of the
  code under test, and repeatable failures.

## D69. Occupancy: centre-sampled bounds on a 10 cm grid, cleared against the start (P7.1)

- **Chose:** `OccupancyGrid` in the core over the arena at 10 cm; each
  object's axis-aligned bounds rasterized by centre sampling with half-open
  edges, closed-form spans per object; the floor skipped; the robot in a
  second pass; Cleared = covered by movable objects in the first update and
  free now; counts for the whole grid or a rectangle.
- **Alternatives:** conservative rasterization (never misses obstacles,
  overstates area); true rotated footprints (exact for planks and the
  blade; more work, not needed for the metrics yet); probabilities per cell
  (for sensor maps, Phase 9); a coarser 25 cm grid (cheaper, loses rubble
  detail); "cleared" as "the robot drove over it" (doesn't measure rubble
  moved).
- **Why:** simple, exact counts that match intuition for area; cheap
  (10,000 bytes, only each object's own cells visited); the cleared state
  is exactly what the doorway and corridor scenarios report.

## D70. Textures: UVs in code, one atlas per object, nearest filtering (P7.2)

- **Chose:** a `uv` per vertex, generated by the shape factories (box 3 × 2
  atlas upright from outside; cylinder side wrap plus two cap squares;
  equirectangular sphere; seam vertices duplicated); images loaded with
  stb_image into a core `Image`, uploaded with nearest filtering and
  clamped edges; t counted from the top everywhere (no flip); a texture
  name per object (scenario `texture`, built-in `checker`, or a PNG under
  `assets/`), cached on first use; missing files warned once and drawn
  plain; the texture tinted by the object's colour; alpha-tested cut-outs.
- **Alternatives:** model files with their own UVs (glTF via a loader:
  needs assets and a library; our shapes are simple); separate textures per
  face (six binds per box); linear filtering or mipmaps (blur pixel art;
  mipmaps may be needed for far, detailed textures later); flipping images
  on load (works, but two conventions invite the upside-down bug).
- **Why:** everything stays generated and unit-testable, one texture per
  object, crisp pixels to match the learner's sprites.

## D71. Art: redrawn in code, the CC BY tileset credited (P7.3)

- **Chose:** every object, robot, floor and wall texture drawn by
  `scripts/make_textures.py` in the style of the learner's sprites
  (deterministic, layouts from P7.2, manifest); furniture fronts and room
  pictures cut from the 2D!PIXX tileset (CC BY 4.0), credited with changes
  listed; the tileset and its licence kept in `assets/third_party/`; a test
  checks proportions, holes, credits and byte-identical regeneration.
- **Alternatives:** using the learner's sprites directly (several are
  watermarked stock images, the rest unlicensed; the learner didn't confirm
  rights); hand-painted PNGs (no reproducibility); free 3D models with
  textures (P10.1's original plan; a different look from the sprites).
- **Why:** the learner's look without licence risk; art versioned and
  tested like code. Any sprite the learner confirms owning can replace its
  redrawn texture.

## D72. Object catalogue: real values in configs/objects.json, kinds by name (P7.4)

- **Chose:** 14 kinds with label, shape, size, mass, friction, rolling
  friction, restitution, texture and optional tint colours, from real
  objects (sports rules, densities); scenario objects by `"kind"` with only
  position, rotation, tint and static allowed; `[x, z]` stands it on the
  floor; the project's catalogue loaded once, a test can pass its own.
- **Alternatives:** properties per scenario (duplicated, drift); kinds
  compiled into C++ (no editing without rebuilding); allowing physics
  overrides per object (ambiguous); densities instead of masses (natural
  for ice, unnatural for hollow balls).
- **Why:** data-driven, checkable against reality, one definition of each
  object for every scenario and for the random sets in P7.5.

## D73. Random sets: a fresh, printed seed; the mix drawn from it; recordings keep the catalogue (P7.5)

- **Chose:** `"seed": "fresh"` makes the app pick a six-digit seed from
  `std::random_device` and print how to repeat it (`--seed` overrides);
  `"random_objects"` (count range, area, optional kinds, max per kind)
  draws kinds uniformly among those not used up, a random colour, heading
  (balls turned any way) and a clear spot by rejection sampling, all from
  the scene's SplitMix64; kinds resolved when the scenario is read;
  recordings (format 3) embed the catalogue's JSON, and replays use it.
- **Alternatives:** time-based seeds (collide within a second, less
  random); random draws during the run (unrepeatable); weighted kind
  choice (sensible later, e.g. more rubble than barrels); Poisson-disk
  placement (even spacing; more code than the look needs); recording the
  resolved objects instead of the catalogue (bigger, and duplicates the
  scenario format).
- **Why:** a different room every run, any run reproducible from one
  printed number, replays immune to catalogue edits.

## D74. The room: world-space tiling, decals for pictures, furniture as static boxes (P7.6)

- **Chose:** a scenario `"room"` with floor and wall textures repeating
  every `tile_metres` via world-space UVs in the shader (dominant plane of
  the normal; GL_REPEAT copies cached separately); pictures and the rug as
  drawn-only decals 5 and 2 mm off their surfaces; furniture as static
  textured boxes against a named wall, turned to face in, and kept clear of
  random objects; one wall cut down (`cutaway`) so the camera sees in.
- **Alternatives:** UVs scaled per mesh (needs per-object meshes or a UV
  scale uniform; world-space is simpler for axis-aligned rooms); pictures
  as thin boxes in the world (physics for decoration); camera-dependent
  wall hiding (better in a free camera; more code; fixed cutaway is enough
  for the default views).
- **Why:** the learner's cabin look with no new physics, a few lines of
  shader, and a format a scenario can describe in data.

## D75. The robot: a drawn-only part model in the blade's frame, opt-in (P7.7)

- **Chose:** `robotModel(bladeTransform, pose)` in the core builds 12
  parts (legs, feet, body, head, antenna rod and ball, arms, hands) from
  boxes, a cylinder and a ball, textured with P7.3's robot pictures, placed
  in the blade's frame behind its back face and composed with the blade's
  transform; arms point from the shoulders to grips on the blade's top
  edge; a pose (walk phase, stride, lean) ready for P7.8. A scenario turns
  it on with `"pusher": {"robot": true}`, which also gives the blade its
  steel-and-stripes texture.
- **Alternatives:** a skinned mesh from a modelling tool (smooth, but
  needs a model file, a loader and skinning); the robot in the physics (it
  would collide and change every measured result); a flat sprite
  billboard of the learner's robot (true to the sprite, but flat in a 3D
  scene, and the sprite's licence is unknown).
- **Why:** the sprite's design in 3D with code a reviewer can read, unit
  tests on its geometry, and no effect on the simulation.

## D76. Robot animation: derived from the blade, time-based, eased exponentially (P7.8)

- **Chose:** `RobotAnimator` (core, app-owned) updated each frame (each
  tick for screenshots) from the blade's velocity, rotation and whether it
  touches a non-static object: walk phase advances with ground speed
  (0.35 m steps), stride eases to speed (full at 1 m/s), lean eases to
  +0.25 rad when pushing, −0.15 when reversing, 0 otherwise, all with
  frame-rate-independent exponential smoothing.
- **Alternatives:** keyframed animation clips from a tool (needs a skinned
  model and an animation system); physically simulated legs (a robotics
  project of its own); per-frame lerp factors (frame-rate dependent).
- **Why:** reads naturally (steps match speed, leans match effort), cheap,
  testable without a GPU, and invisible to the simulation.

## D77. The pixel look: draw at 240 rows into an FBO, blit up with nearest (P7.9)

- **Chose:** the renderer draws the scene into its own framebuffer (colour
  texture + depth) `pixel_height` rows tall (the window's shape kept), then
  `glBlitFramebuffer` with `GL_NEAREST` to the window; the panel is drawn
  after at full size. Scenario `"look": {"pixel_height": 240}` (random room
  uses 240), `--pixel ROWS`, the P key toggles.
- **Alternatives:** a fragment-shader "pixelate" post-process (same result,
  another shader and quad); just pixel-art textures (inconsistent pixel
  sizes, smooth edges); rendering the window itself small (the panel would
  be blocky and the OS scales with blur).
- **Why:** one consistent pixel grid matches the sprite art; a blit is a
  single call; switchable for debugging and comparison.

## D78. Showing the floor map: panel pictures plus a floor overlay (P7.10)

- **Chose:** `occupancyImage` (one pixel per cell, north up) for the
  panel's Start and Now pictures, uploaded each frame and drawn with
  `ImGui::Image`; `addOccupancy` draws non-free cells as squares just above
  the floor (overlay 9, off at start), cleared ones crossed. The grid keeps
  its baseline map (`startAt`). The app owns the grid, built with the scene
  for scenarios.
- **Alternatives:** a top-down camera view only (shows objects, not the
  map); a textured quad on the floor (needs a dynamic texture in the draw
  list); keeping the before-picture in the app (the grid already knows its
  baseline).
- **Why:** before/after side by side makes the robot's effect obvious; the
  floor overlay ties each cell to the scene; everything except the upload
  is plain code tested without a GPU.

## D79. Paths and drives in the scenario file (P7.11)

- **Chose:** `"path": {name, min, max}` (a rectangle), scored by
  `OccupancyGrid::clearance` as free now, free at start and cleared
  percentages; `"drive": [{at, move}]` (seconds) turned into ticks by
  `driveKeys` and used for headless runs and screenshots instead of the
  demo drive. The blocked doorway gets both; its drive backs off and pushes
  in at angles because a straight push jams.
- **Alternatives:** a path as a polyline with a width (more general, more
  to explain); scoring by object displacement (doesn't say if the way is
  open); per-scenario drives in C++ (not data; P7.14 will extend these
  scripts to every scenario).
- **Why:** the score is the occupancy map the learner can see; data-driven
  drives repeat exactly and can be edited without rebuilding.

## D80. Settling measured from velocities, with a hold (P7.12)

- **Chose:** `SettleTimer`: free objects only; moving if speed > 5 cm/s or
  turn rate > 0.5 rad/s; start at the first motion, end at the last,
  settled after 0.5 s of quiet; counts objects displaced over 5 cm. The app
  records it after every step and prints/panels it; a replay seek restarts
  it. Stack collapse is a domino line into two light towers, on MuJoCo,
  pushed once by a drive that stops.
- **Alternatives:** the engines' sleep flags (differ per engine);
  kinetic-energy threshold (mass-weighted: a heavy crate creeping hides a
  light one tumbling); settled = "below limit right now" (ends at pauses).
- **Why:** comparable across engines, robust to pauses, simple to explain.

## D81. The path over time: 0.25 s samples, longest flat stretch (P7.13)

- **Chose:** `PathTimeline` samples the path's free and cleared shares
  every 0.25 s (the app updates the floor map only for samples); the
  headless report prints one line a second and the longest flat stretch;
  the panel plots both curves. The narrow path is a 1.8 m corridor of
  generated crates and rubble, box engine, driven straight for 8 s.
- **Alternatives:** sample every tick (1,200 rasterizations for no extra
  insight); write a CSV now (Phase 8 brings CSV output for benchmarks);
  detect jams from the pusher's speed (depends on how each engine drives
  the pusher, and the task is about the floor, not the robot).
- **Why:** cheap, engine-independent, and shows shift vs clear vs jam.

## D82. Scripted runs: drive + run_seconds, takeover for good (P7.14)

- **Chose:** each Phase 7 scenario has `"drive"` (P7.11) and
  `"run_seconds"`; headless without `--ticks` runs that long; the window
  follows the drive through `TakeoverInput` (script until an arrow key
  moves, then the keyboard for good), stops at the run's last tick, prints
  `metricLines()` and the state hash, and pauses. Screenshots print the
  same lines.
- **Alternatives:** separate script files per scenario (one more file to
  keep in step); recordings as the scripts (not hand-editable, and the
  catalogue/seed baggage); give control back when you let go (replays moves
  in a world the script didn't plan for).
- **Why:** the scenario file is the whole demo, readable and editable;
  one metrics function makes headless and window agree by construction.

## D83. One metrics report for every scenario run (P7.15)

- **Chose:** `RunMetrics` records after every step: free and static
  counts, touching pairs now and their peak (time of the first peak), free
  objects' straight-line displacement (total, mean, most), and the contact
  graph among free objects (links, density, links per object). Printed with
  the path and settling lines by `metricLines()` in every mode, and in the
  panel's Metrics section; restarted on reset and on replay jumps.
- **Alternatives:** path length travelled (needs integrating every step,
  and the map cares about end positions); density over all objects
  including the floor (always near-complete through the floor); a metrics
  file per run (Phase 8's CSV output will cover files).
- **Why:** covers the plan's list with definitions simple enough to state
  in one sentence each, identical across engines.

## D84. The pipe and plank jam: a hand-built heap at a narrow gap (P7.16)

- **Chose:** optional P7.16 built at the learner's request: a 15-piece
  criss-cross heap listed by hand plus 6 generated loose pieces, MuJoCo, a
  1.2 m gap, a 3 m blade for 6 s, run 14 s; no new code.
- **Alternatives:** generate the heap (the generator never stacks); a
  pile dropped from height (slower to settle, less controlled); our box
  engine (nothing rolls or tips).
- **Why:** the densest contact scene of the four, and the jam is caused by
  the gap, which a controlled change proves.

## D85. Benchmark scenes: one generated recipe, constant crowding (P8.1)

- **Chose:** `scripts/make_bench_configs.py` writes `configs/bench_{50,
  100,250,500}.json`: box engine, a square rubble field of N objects at 1.5
  per square metre (crates 10%, planks 5%, pipes 5%, boxes 30%, rubble 50%,
  counts by largest remainder), seed 1000 + N, the robot driving through
  the middle for 8 s, run 10 s. A test checks the files equal the script's
  output, load without warnings and hold exactly N objects.
- **Alternatives:** a fixed floor for every size (crowding grows with N);
  hand-written files (drift); MuJoCo versions now (P8.2 can add an engine
  switch; the plan's sizes are about our engine's scaling first).
- **Why:** a fair scaling curve needs exactly one variable.

## D86. Benchmark mode: offscreen, one tick a frame, glFinish (P8.2)

- **Chose:** `--benchmark` runs warm-up (default 120, dropped) plus
  `--ticks` or run_seconds, one tick per frame, timing `world.step` alone;
  drawn mode renders each tick into an `OffscreenTarget` (1280 × 720) in a
  hidden window with `glFinish`; `--headless` skips drawing. Samples
  (frame, sections, active objects, candidates, contacts, draw calls) are
  kept by a `BenchmarkRecorder` for P8.3's CSV and P8.4's summaries.
- **Alternatives:** a visible window with swap interval 0 (opens a window
  during tests and steals focus; compositors can still throttle); GPU
  timer queries (precise GPU time but async and more code; glFinish is
  enough for whole frames); timing through `timedStep` (includes
  recording and scenario metrics).
- **Why:** repeatable, never disturbs the learner, and times exactly the
  work being compared.

## D87. Benchmark CSV: one row per frame, run details on every row (P8.3)

- **Chose:** `--csv FILE` with `--benchmark` writes the header in
  `kBenchmarkCsvHeader` and a row per measured frame (ms with 3 decimals;
  export_ms and dirty 0 until Phase 9), with scenario, seed, tick, engine,
  mode, build type ("debug"/"optimised", the replay's `buildKind`) and
  hardware (CPU from sysctl with core count, plus GL_RENDERER when drawn).
- **Alternatives:** a metadata header block then numbers (harder to merge
  runs); JSON lines (bigger, less tool support for quick plots); per-run
  summary only (loses the distribution).
- **Why:** trivially loaded and merged; each row self-describing.

## D88. Summaries: type-7 percentiles, fps from total time (P8.4)

- **Chose:** `percentile(values, p)` with linear interpolation between
  ranks (rank = p/100 × (n − 1), NumPy's default), throwing for no values
  or p outside 0–100; `summarise` gives frames, average fps (frames ÷
  total time), frame p50/p95/max, mean simulation/broadphase/contact/
  render ms, and mean contact pairs, candidates, awake objects and draw
  calls. Benchmark samples now count touching pairs, not contact points
  (CSV column `contact_pairs`).
- **Alternatives:** nearest-rank percentiles (steppy, disagrees with
  tools); mean of per-frame fps (overweights fast frames); `nth_element`
  per percentile (faster per call, no gain at n = 1,200).
- **Why:** standard, checkable against Python, and each number answers a
  real question (typical, slow tail, worst, where the time goes).

## D89. One script for all benchmarks: Release, 3 runs, summary.csv (P8.5)

- **Chose:** `scripts/run_benchmark.sh [out]` builds `build-release`,
  runs each size × {headless, drawn} × RUNS (3), writing raw per-frame
  CSVs and `summary.csv` (one row per run via the new `--summary FILE`);
  environment overrides (RUBBLESIM_BIN, SIZES, RUNS, TICKS, WARMUP) let the
  test run it quickly with the debug build.
- **Alternatives:** a Python driver (another dependency for a loop); the
  summary parsed from printed text (fragile); one run per size (no
  spread).
- **Why:** one command, the same numbers as the C++ summary, checkable.

## D90. Instanced rendering for shapes (P8.6)

- **Chose:** `batchItems` groups shapes by (mesh, texture, tiling) in
  first-seen order into `InstanceData` (model matrix, normal matrix,
  colour; 112 bytes); the renderer uploads each batch to one shared
  instance buffer (orphaned with glBufferData, GL_STREAM_DRAW) and draws
  it with glDrawElementsInstanced; attributes 3–10 with divisor 1; flat
  decals keep the uniform path (`instanced` flag in the shader).
- **Evidence:** `sample` profile 64% in glDrawElements, 20% in uniform
  updates; 509 draw calls at 500 objects. After: 5 calls; 1.07 → 0.45 ms
  median frame at 500 objects (Release); seven reference screenshots
  byte-identical.
- **Alternatives:** sort by texture only (still a call per object); merged
  static meshes (objects move); multi-draw indirect (GL 4.3, macOS has
  4.1); computing the normal matrix in the shader (an inverse per vertex).
- **Why:** the plan allowed instancing only if draw calls dominate; they
  did, by far.

## D91. The README's benchmark table is generated and checked (P8.7)

- **Chose:** `scripts/benchmark_table.py` writes the table between
  markers from `benchmarks/results/summary.csv` (medians of the runs);
  `run_benchmark.sh` calls it for the default folder; ctest runs `--check`.
  summary.csv is committed, raw frames aren't (3.5 MB, regenerable).
- **Alternatives:** a hand-written table (drifts); committing raw frames
  (large, churn on every run); best-of-runs (flatters).
- **Why:** meets Phase 8's "done when" literally, and stays true.

## D92. The sensor: a fixed camera with its own framebuffer (P9.1)

- **Chose:** `"sensor"` in the scenario (position, look_at, fov, near,
  far, width, height; checked), `sensorOf` with a default above the
  arena's front edge seeing the whole floor; `projectToPixel` (core) for
  checks; the app draws it into an `OffscreenTarget` with no debug lines,
  no grid and no pixel look; `--sensor FILE` with `--screenshot` saves it
  (PPM for now; PNG in P9.2).
- **Alternatives:** export the window (depends on window size, view and
  overlays); mount it on the robot now (useful later; a fixed view makes
  frames comparable across runs).
- **Why:** exports must not depend on how someone happens to be looking.

## D93. RGB export: read RGBA, flip once in the core, PNG by extension (P9.2)

- **Chose:** the sensor reads RGBA with glReadPixels, `fromBottomUpRows`
  (core, tested) flips it to top-row-first, and `--sensor FILE.png` saves
  a PNG (stb_image_write) while any other name saves a PPM (`savePpm`).
- **Alternatives:** flip while rendering (a negative-height projection:
  also flips triangle winding and culling); stb's
  `stbi_flip_vertically_on_write` (a global flag affecting every write).
- **Why:** one explicit, testable flip; everything after it is
  conventional image data.

## D94. Depth: axis depth in millimetres, 16-bit PGM, 0 = no return (P9.3)

- **Chose:** read GL_DEPTH_COMPONENT as floats from the sensor's FBO,
  `linearDepth` (inverse projection), `depthFromBuffer` (flip, round to
  mm, cap 65,535, background 0), `savePgm16` (P5, big-endian),
  `depthPreview` (stretched to the image's own nearest → white and
  furthest → dark grey; nothing → black); `--depth FILE.pgm` with
  `--sensor`, preview beside it.
- **Alternatives:** float32 files (TIFF/EXR, bigger, more dependencies);
  write linear depth from the fragment shader into a colour target (an
  extra pass, precision games); range along the ray (less common in
  datasets); 16-bit PNG (stb can't write it).
- **Why:** matches depth-camera conventions; exact and simple to read;
  validated analytically.

## D95. Object-ID mask: R32UI target, flat ids per instance, id + 1 (P9.4)

- **Chose:** `DrawItem::maskId` (object id + 1; the robot model takes
  the pusher's; wall pictures 0), carried per instance (location 11,
  glVertexAttribIPointer); `id.vert/id.frag` write it with the same
  batches, depth test and cut-out discard; an `OffscreenTarget` of kind
  Ids (GL_R32UI); read with GL_RED_INTEGER; `idsFromBuffer`, `saveIdPgm`
  (16-bit), `idPreview` (golden-ratio hues); `--ids FILE.pgm`.
- **Alternatives:** encode ids as RGB colours (blending at edges unless
  every state is perfect; harder to read back); a separate per-object
  draw (one call per object again); 32-bit TIFF (more dependencies; 16
  bits hold 65,535 objects).
- **Why:** exact by construction, lined up with the colour image.

## D96. Occupancy export: the core grid's picture, one pixel per cell (P9.5)

- **Chose:** `--occupancy FILE.png` with `--headless` or `--screenshot`
  saves `occupancyImage(grid, Now)` (P7.10's picture) after the run; no
  GPU; the demo scene (no map) is refused.
- **Alternatives:** ROS-style grey levels (free 254, occupied 0, unknown
  205: no "robot" or "cleared"); scaled-up images (bigger, same data);
  a CSV of cells (bulkier, less viewable).
- **Why:** reuses tested code; four states stay distinct; the metadata
  will carry the legend and geometry.

## D97. Contact heatmap: impulse per 10 cm cell, log colour scale (P9.6)

- **Chose:** `ContactHeatmap` (core, same cell layout as the occupancy
  grid) adds every step's normal impulses (clamped at 0) at each contact
  point's (x, z); the app keeps one per scenario run, cleared with the
  other measurements; `heatmapImage` uses a hot-metal ramp on a log scale
  (unit = largest / 1000); `--heatmap FILE.png` headless or with a
  screenshot, printing the hottest cell and the total.
- **Alternatives:** count contacts (ignores strength); peak impulse per
  cell (one hit dominates); linear scale (only the hottest cell visible);
  splat impulses over neighbouring cells (smoother, less exact).
- **Why:** physically meaningful totals, readable picture, no GPU.

## D98. Pose and contact JSON: scope fields, exact floats, ordered keys (P9.7)

- **Chose:** `export/FrameExport` (core): `posesJson` and `contactsJson`
  with `"format"`, `"version": 1`, frame and time; poses carry the scope's
  object-state fields plus size and is_kinematic, orientation as named
  w/x/y/z; contacts carry ids, point, normal, relative velocity,
  penetration, normal and friction impulse; floats as shortest round-trip
  doubles; `ordered_json`; `--poses` / `--contacts` for the last frame.
- **Alternatives:** one combined file (the scope lists separate folders);
  CSV (nested data doesn't fit); quaternions as arrays (component order
  ambiguity); rounding to 6 decimals (loses exact comparison).
- **Why:** matches the scope's layout; exact for P9.11; readable.

## D99. metadata.json: the scope's fields plus how to read the exports (P9.8)

- **Chose:** `export/Metadata` (core): the ten scope fields (object_types
  as counts per shape; robot_tool_type as the blade's dimensions;
  camera_params with position, look-at, fov, near/far, size, pinhole
  intrinsics and image origin), plus conventions (units, depth in mm along
  the axis, id + 1, floor grid geometry and the occupancy legend from
  `cellColour`) and the build; `--metadata FILE`, written last so it lists
  every output. Contact JSON renamed to the scope's names (frame_id,
  contact_pairs, contact_position, contact_normal, contact_strength_proxy).
- **Alternatives:** a 4 × 4 projection matrix instead of intrinsics (less
  familiar to vision tools); a legend in a separate file; keeping P9.7's
  shorter names (not the schema).
- **Why:** a file a tool can use to interpret every export without our
  code, checked by projecting poses into the mask.

## D100. Export runs: the scope's folder, frames named by tick, 16-bit PNG (P9.9)

- **Chose:** `--export-frame N` (repeatable) with `--output DIR`
  (default `output`). It writes the next free `scenario_NNNN` folder:
  - `frames/<kind>/frame_NNNN.<ext>` for the 7 kinds, numbered by tick;
  - `replay.json`, recorded during the run or copied from the replay;
  - `benchmark.csv`, one row per tick with `export_ms`;
  - `metadata.json` last, with relative path patterns and
    `exported_frames`.

  Depth and ids are written as 16-bit greyscale PNGs, through our own
  chunk writer with stb's zlib. Previews are left out of the layout.
  Videos wait for Phase 10.
- **Alternatives:**
  - Keep PGM. It's exact, but not the scope's PNG and about 30 times
    larger.
  - Add libpng or zlib as a dependency for 16-bit PNG.
  - Number frames by export order (0, 1, 2), which would no longer match
    `frame_id`.
  - Overwrite `scenario_0001`, which loses earlier exports.
  - Use absolute paths in the metadata, which breaks if the folder is
    moved.
- **Why:**
  - It's the scope's layout.
  - The folder describes itself and can be moved.
  - It can be regenerated from its own replay, byte for byte.
  - It adds no new dependency.

## D101. The live sensor view: overlay 0, its own window, 10 Hz (P9.10)

- **Chose:**
  - Overlay 10, "sensor" (key 0, off at start). It draws the frustum
    (lens to the image corners at the look-at distance, the rectangle,
    an up-triangle and a target cross, on top) and opens a fixed
    bottom-right "Sensor" window.
  - The window has four modes, all made by the same `captureSensor` as
    the exports: camera, depth preview, ID preview, and contacts marked
    on the picture.
  - The picture refreshes at most 10 times a second in the window, and
    every time in screenshots.
  - `--sensor-view MODE` opens it from the command line.
- **Alternatives:**
  - A section inside the control panel. That panel is already taller
    than the screen.
  - Refreshing every frame, which costs 10 to 30 ms in Debug because
    `glReadPixels` stalls.
  - Asynchronous readback through PBOs: no stall, but more code. Noted
    as the next step if it's ever needed.
  - Showing the contact heatmap instead. It is a floor map, not the
    sensor's view, and is exported already.
  - Drawing the frustum to the far plane, 30 m away, which would leave
    the screen.
- **Why:**
  - What the window shows is exactly what an export saves, and the
    check proves it.
  - It costs nothing while off.
  - 10 Hz is a realistic sensor rate.

## D102. Exports check themselves; schemas as tables; costs per file (P9.11)

- **Chose:**
  - `export/ExportCheck` (core), in four steps: presence, schemas
    (`{name, kind}` tables per file type), value checks (unit length, no
    negative push, unique ids), and cross-file checks (mask ids and
    contact ids are in the poses; frame ids match file names; picture
    sizes match the camera and the grid; depth and ids are 16-bit).
    Problems are sentences.
  - Each export run checks itself last and fails if anything is wrong.
    `--check-export DIR` runs the same check on any folder.
  - `export/ExportStats`: every file's time and size go into
    `export_stats.csv`, with a per-kind summary printed. Timings stay out
    of metadata.json.
- **Alternatives:**
  - A JSON Schema file and a validator library: a new dependency, and it
    can't express the cross-file checks.
  - A Python-only validator: doesn't ship with the app.
  - Checking only in tests: users' exports would go unchecked.
  - Timings in the metadata: two exports would no longer be identical.
- **Why:**
  - The data's reader is the customer, so the checks read the data the
    way a reader would.
  - The checker ships with the app, and is proven by fault injection.
  - The costs are measured: PNG compression dominates.

## D103. The visual pass: clean start, compact panel, retro demos, framed views (P10.1)

- **Chose (the learner's four picks at the graphics alert):**
  - Overlays all start off; `--show debug` turns on the everyday seven.
  - A compact panel (250 px, most sections closed); `--expand-panel`
    restores the full one, which the pixel-position checks use.
  - Every demo scenario dressed in the cabin look: pixel look, plank floor
    and boarded walls, textured pieces (three new textures: concrete,
    plank, pipe), the robot, and inner walls in the wall texture. No
    furniture or cutaway, because those are physics.
  - Each scenario's first camera frames the action right of the panel.
  - The floor grid is hidden on a plank floor.
- **Alternatives:**
  - Keep the debug view as the default: honest about the internals, but a
    visitor sees boxes and numbers before the scene.
  - Rewrite the panel checks for the new layout: more work, and the old
    checks would no longer test what they were written for.
  - Random tints per textured piece: one more random draw would move every
    later piece.
  - Automatic framing from the objects' bounds: more code, and a hand-tuned
    view per scenario was what was asked.
- **Why:** P10 is about a demo someone else watches. Looks stay in data the
  physics never reads, and a test proves it byte for byte for every demo.

## D104. Demo scripts: short names, Release by default, export through a recording (P10.2)

- **Chose:**
  - Six short demo names shared in `scripts/demo_list.sh`; anything after
    the name passes straight to rubblesim.
  - The fast (Release) build by default, as `run_benchmark.sh` does;
    `RUBBLESIM_BIN` overrides (the test uses the debug build).
  - Exports: record headless, pick evenly spaced ticks including the first
    and last (`FRAMES`, default 10), replay and export; the export's own
    check decides success.
- **Alternatives:**
  - Export during the first run: no recording beside the frames, so a
    random room couldn't be reproduced.
  - One script with subcommands: the plan and the scope name two scripts.
  - Fixed ticks (every second): a short run would get one frame, a long
    one hundreds.
- **Why:** the demo and the video must be one command each and repeatable,
  and every dataset should carry what is needed to remake it.

## D105. Replay video: pictures at fixed ticks, PNG files, then ffmpeg (P10.3)

- **Chose:**
  - `--video DIR`: rubblesim draws a picture every 120 / fps ticks
    offscreen, through the same `drawStill` as screenshots.
  - PNG files in a temporary folder.
  - `make_video.sh` encodes them with ffmpeg as H.264, yuv420p, CRF 20,
    faststart. A demo is recorded first, and the recording is kept beside
    the video.
- **Alternatives:**
  - Screen-record the window: frames drop when the machine is busy, and
    the recording would include the desktop.
  - Restart rubblesim per picture, as `clip.sh` does: the cost grows with
    the square of the length.
  - Pipe raw frames into ffmpeg: faster and with no temporary files, but
    harder to test and debug apart, and stdout carries rubblesim's own
    messages.
  - Encode inside rubblesim (libav): a large new dependency.
- **Why:** real-speed video on any machine; every picture is provably the
  data at its tick; ffmpeg stays an outside tool.

## D106. The demo video: one script, real shots, retro captions (P10.4)

- **Chose (the learner's picks):** captions for each step plus title and
  end cards; silent; retro pixel text (ProggyClean, the panel's font);
  about 75 s (73.7 s).
- **How:**
  - `scripts/make_demo_video.py` (Python, because cards and captions need
    image drawing) films each shot with `--video` from a recording and
    overlays the captions with ffmpeg.
  - Speed comes from the picture rate.
  - Shots are joined without re-encoding.
  - New options: `--camera` and `--panel-sections`.
- **Alternatives:**
  - Screen recording: frames drop and the shots can't be repeated exactly.
  - A video editor: by hand, and not repeatable.
  - ffmpeg's `drawtext` filter: not in this ffmpeg build, and not
    pixel-crisp.
  - Narration with the computer's voice: sounds robotic.
  - Music: no licensed track.
- **Why:** the video is remade with one command whenever the look changes,
  and every frame is the real simulation.

## D107. Technical documents checked against the code (P10.5)

- **Chose:** three hand-written documents (`architecture.md`,
  `collision_system.md`, `replay_system.md`) that quote the code's
  constants, and a test (`check_docs.py`). The test checks:
  - links and anchors resolve;
  - module names exist, with exact case;
  - 15 quoted numbers match the line in the code that sets them.
- **Alternatives:**
  - Generated API docs (Doxygen): they list functions but don't explain
    the design, and the header comments already do the listing.
  - Documents with no checks: they go stale silently.
  - Generating the numbers into the documents: needs a template step,
    and the documents become harder to read and edit.
- **Why:** an interviewer reads design and trade-offs, not function lists.
  The check is cheap and catches the usual drift, a changed default.

## D108. Results tables generated from saved measurements; limitations with evidence (P10.6)

- **Chose:**
  - `scripts/results_tables.py` measures the scenarios and an export into
    CSVs and writes the scope's three tables into `docs/results.md`,
    between markers, with hand-written explanations around them.
    `--check` runs in the tests.
  - The performance table reuses the benchmark's `summary.csv`.
  - `docs/limitations.md` is a table per area: the limitation, its
    measured effect, the evidence and the fix.
- **Alternatives:**
  - Typing the numbers in by hand: drifts and can't be re-measured.
  - Generating the whole document: there is no room to explain what the
    numbers mean.
  - Measuring in the test itself: the test build is unoptimised and
    rounds differently, so its numbers aren't the results.
  - A short bullet list of limitations: it doesn't show they were
    measured.
- **Why:** the scope says "include limitations honestly" and "skip
  benchmark tables" is on its do-not list. Generated tables and evidence
  for each limit make the results believable, and one command refreshes
  them.

## D109. One technical report in Markdown, its numbers checked (P10.7)

- **Chose:** `docs/technical_report.md`, structured like a short paper:
  abstract, problem, design, method, results, limits, process, lessons,
  future work. It links to the detailed documents instead of repeating
  them. A test recomputes its measured numbers from the saved CSVs and
  its test counts from the repository.
- **Alternatives:**
  - A PDF (LaTeX or pandoc): looks formal, but it can't be read on GitHub
    without downloading, and no PDF tool is installed here. Markdown can
    be turned into a PDF later.
  - Only the README: too long once it holds design, method and process.
  - Copying the full tables in: two copies drift apart.
- **Why:** it reads on GitHub, it is one link to send, and its numbers
  can't silently go out of date.

## D110. The README: the scope's order, real media, generated tables, checked commands (P10.8)

- **Chose:**
  - The README follows the scope's 17 points: GIF first, then why,
    features, diagram, one section per system with a picture, results,
    build, run and keys, tests, limitations, future work and a document
    index.
  - Media lives in `docs/media/`, drawn offscreen from real runs.
  - The results tables are filled by `results_tables.py`.
  - A test checks links, sections, the GIF and every command-line option.
- **Alternatives:**
  - A short README pointing to the documents: a first-time visitor
    leaves before clicking.
  - Media taken from the study demos: older looks, and named for tasks.
  - An MP4 at the top: GitHub doesn't autoplay video files in a README,
    but GIFs play.
  - Hand-written tables: they drift.
- **Why:** the README is what a recruiter or interviewer sees, often for
  under two minutes. It has to show the project moving, be accurate, and
  stay accurate.

## D111. MIT license; CI on Linux and macOS without GPU checks; report unsettled runs as they are (P10.9)

- **Chose (the learner's picks):** the MIT license, and GitHub Actions on
  `ubuntu-24.04` and `macos-15`.
  - Each job builds Debug and runs `ctest -LE gpu`, caching the fetched
    dependencies.
  - The formatting check stays local.
  - The workflow was tested first in a Docker Ubuntu 24.04 container.
  - Failures found there were fixed in code: includes, a GCC warning,
    longer run limits.
  - The jam's "still moving at 18 s" is reported rather than tuned away.
- **Alternatives:**
  - Apache 2.0: adds a patent grant, longer.
  - No license: no one may reuse the code.
  - macOS-only CI: the most likely to pass, and proves the least.
  - Running GPU checks under a software renderer (Mesa llvmpipe): possible
    on Linux, but slow and gives different pixels.
  - Tuning MuJoCo (no-slip passes, stiffer contacts) until the jam
    settles: it changes every MuJoCo result at the end of the project.
    It is listed as the fix instead.
  - Shortening the run so it ends in a quiet moment: that hides the
    behaviour.
- **Why:** a second compiler and platform are the cheapest way to find
  hidden assumptions, and they found six. Honest reporting was the
  project's rule from the start.

## D112. The clean-machine check is a script that follows the README itself (P10.10)

- **Chose:** `scripts/clean_machine_check.py`:
  - it clones into a temporary folder and runs every command from the
    README's bash blocks;
  - commands that open a window run headless instead, and the report
    says so;
  - it exits 1 on any failure.

  Both things it found were fixed at the cause: the test that only held
  in Debug, and the report's numbers going stale.
- **Alternatives:**
  - Following the README by hand once: it can't be repeated, and it is
    easy to skip a step.
  - A fresh macOS user account or virtual machine: closer to a new
    machine, but heavy. Linux in Docker (P10.9) already covers a clean
    system.
  - Opening the windows: steals focus on a shared laptop.
  - Making the docs check ignore re-measured numbers: hides real drift.
- **Why:** the plan's done-when is that a stranger succeeds with the
  README alone. A script makes that checkable at any time, including
  against the published copy once it is pushed.


## D113. A short README that opens with a longer robot demo (after Phase 10)

- **Chose:**
  - the README is cut from 459 lines to about 140: what it does, how to
    build and run it, the commands, two result tables, how it works, the
    limits and the license;
  - only two badges, no diagram or extra pictures;
  - it opens with a 49-second GIF of what the robot can do, made by
    `scripts/make_readme_gif.py` from scripted runs.
- **Alternatives:**
  - Keep the scope's 17 README sections (D110): complete, but the learner
    found it long and over-styled.
  - An MP4 in the README: GitHub only plays videos uploaded through its
    website, not ones committed to the repository.
- **Why:** the learner asked for concise text and a longer demo of the
  robot up front. The detail already lives in `docs/`, and the README
  links to it. The checks still cover every link, command and table.
