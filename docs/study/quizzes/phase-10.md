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

## P10.2 Demo scripts

**Q10.2a** Why does `export_demo_frames.sh` record the run and export from
the replay instead of exporting during the first run?

> The export folder then holds the exact recording the frames came from,
> so anyone can re-export or check them, even for a fresh random seed.
> The replay is deterministic, so the frames are those of the recorded run.

You:

**Q10.2b** Which ticks do 10 frames of a 900-tick run export, and why that
formula?

> 0, 100, …, 900: tick = 900 × i / 9. Dividing by FRAMES − 1 includes both
> the first and the last tick, so the dataset shows before and after.

You:

**Q10.2c** Why does the script refuse `FRAMES=0` itself instead of letting
rubblesim decide?

> With no `--export-frame`, `--replay` alone would open the replay window.
> Checking inputs first, with exit code 2, means bad input never starts
> anything.

You:

**Q10.2d** *Interview:* "What does `exec` do at the end of `run_demo.sh`?"

> It replaces the shell process with rubblesim: no extra process waits,
> signals such as Ctrl-C go straight to the app, and the app's exit code
> is the script's.

You:

**Q10.2e** *Interview:* "How do you test a shell script?"

> Run it for real from a test (here against the debug build through
> RUBBLESIM_BIN): check outputs, exit codes, files written and cleaned up,
> and plant bugs to prove each check can fail.

You:

## P10.3 Replay video

**Q10.3a** Why must `--fps` divide 120?

> Pictures must fall on ticks the same distance apart. With 120 ticks per
> second, 30 fps gives one every 4 ticks. 7 fps would need 17.14 ticks, so
> the spacing would vary and the motion would stutter.

You:

**Q10.3b** The computer takes 200 ms per picture in the debug build. Does
the video play slowly?

> No. Pictures are taken at fixed simulated ticks, not by the clock, so
> the video always plays at real speed. Only making it takes longer.

You:

**Q10.3c** What does yuv420p mean, and why ask for it?

> Brightness at full resolution and the two colour channels at half width
> and half height. Eyes barely notice the lost colour detail, it halves
> the data, and almost every player requires it.

You:

**Q10.3d** How is "picture i is tick i × stride" proven?

> The test draws picture 2 of a 30 fps video (tick 8) and compares it pixel
> for pixel with `--screenshot --ticks 8`. They are identical, and picture 1
> differs.

You:

**Q10.3e** *Interview:* "Why write PNG files instead of piping frames to
ffmpeg?"

> The two programs stay separate: each can be tested alone, the pictures
> can be kept (`KEEP_FRAMES`) and reused for a GIF, and a failure shows
> which side broke. The price is temporary disk space and PNG compression
> time. A pipe would be faster and is a fine next step.

You:

**Q10.3f** *Interview:* "What are I-frames and P-frames?"

> An I-frame is a complete picture coded on its own; you can jump to it.
> A P-frame stores motion vectors and the leftover difference from an
> earlier frame, so it is much smaller. B-frames can also use later frames.

You:

## P10.4 Demo video

**Q10.4a** How is the debug shot slowed to half speed without blur?

> It draws 60 pictures per simulated second and plays them at 30. Every
> picture is a real simulation moment; nothing is blended or doubled.

You:

**Q10.4b** How does the scrub make the panel's tick counter run backwards?

> The panel is drawn into each picture. Reversing the order of the last
> two seconds of pictures (ffmpeg's `reverse`) plays the counter and the
> timeline slider backwards along with the scene.

You:

**Q10.4c** Why are all shots encoded with identical settings?

> So ffmpeg's concat demuxer can join them by copying the streams: no
> second encode, so no extra quality loss and it takes no time.

You:

**Q10.4d** Why did the captions first read "Real-zime" and "0 006"?

> At Pillow's size 13, ProggyClean's 13-pixel grid didn't line up with
> Pillow's pixels, and with smoothing off some pixels were lost. Size 16
> matches the font's design, and a test checks "t" against "z" and that a
> full stop shows.

You:

**Q10.4e** *Interview:* "Why should anyone trust your demo video?"

> Every shot is drawn from a saved recording at fixed ticks, and the
> recordings ship beside the video. The same replays can be re-run
> headless, checked against their checkpoints, exported, or re-filmed.
> The numbers on the last card come from the README's measured table.

You:

## P10.5 Technical docs

**Q10.5a** What is "the one rule" in `architecture.md`, and what does it
buy?

> The simulation never reads anything the presentation writes. Rendering,
> the panel, profiling, recording and export only read a frozen view after
> a step. So headless, windowed, screenshot, video and profiled runs give
> the same state hash, and replays and exports can be checked bit for bit.

You:

**Q10.5b** How does the docs test stop a document going stale?

> It pairs each number quoted in a document with the line in the code that
> sets it (for example "eight passes per step" with `int iterations = 8;`).
> Change either and the test fails until both agree. It also checks every
> link, anchor and module name.

You:

**Q10.5c** Why does the module check compare names as text instead of
asking whether the file exists?

> macOS's file system ignores case, so `KeyFrames.h` "exists" when the file
> is `Keyframes.h`. Comparing against the real list of file names catches
> a wrong case that would break on Linux.

You:

**Q10.5d** *Interview:* "Walk me through your architecture in two
minutes."

> A core library with no window holds the simulation, the two physics
> engines behind one interface, replay, rendering's CPU side, profiling
> and export; the program adds the window, panel and modes. The world's
> changing state is one copyable struct; `World::step(command)` is the
> only way it changes. Each frame a fixed-step clock turns real time into
> whole 1/120 s steps; an input source (keyboard, script or replay) gives
> each step's command; then a read-only snapshot is drawn in a few
> instanced batches. Determinism comes from the fixed step, a seeded RNG,
> sorted pairs and no fused multiply-add, and is tested every tick.

You:

## P10.6 Results and limitations

**Q10.6a** What are the scope's three required tables, and where does each
one's data come from?

> Scenarios (objects, contact pairs, settling time, path cleared), from
> headless runs saved in `scenarios.csv`. Performance at 50–500 objects
> (FPS, p50/p95, simulation, broadphase and render time), from the
> benchmark runs in `summary.csv`. Exports (resolution, time and file size
> per output), from one export run in `exports.csv`.

You:

**Q10.6b** Why does the parser test use a made-up report as well as real
ones?

> Real reports can contain equal numbers by chance. The doorway is 100%
> free and 100% cleared, so reading the wrong percentage still passes. The
> sample has every number different, so reading the wrong field always
> fails.

You:

**Q10.6c** Why does "measure" run each scenario three times?

> To get a median cost per tick, since timing varies, and to confirm
> determinism: if the three state hashes differ it stops, because the
> other numbers would then not be repeatable.

You:

**Q10.6d** *Interview:* "What are the biggest limitations of your
simulator?"

> Our box engine has no rotation and collides every shape as its
> axis-aligned box, so towers drop instead of tipping (2.4 m high against
> 0.6 m on MuJoCo); MuJoCo is used where that matters. Determinism is only
> for the same binary on the same machine. The robot is a kinematic blade
> on an open-loop script, so a jam can't be recovered from. The sensor is
> ideal, with no noise. Each one is measured in `limitations.md`, with a
> fix.

You:

## P10.7 Technical report

**Q10.7a** What are the three design choices in section 2 of the report?

> One copyable world state that only `World::step(command)` changes; a
> presentation that only reads a frozen snapshot; and a fixed 1/120 s step
> fed by interchangeable input sources (keyboard, script, takeover,
> recording).

You:

**Q10.7b** Why do drawn benchmarks call `glFinish` each frame?

> OpenGL calls only queue work for the GPU. Without waiting, the frame
> time would measure queuing, not drawing. `glFinish` waits for the GPU,
> so its work is counted.

You:

**Q10.7c** Which of the report's numbers are checked automatically, and
which aren't?

> Checked: the measurements (recomputed from the CSVs) and the test
> counts (counted from the repository). Not checked: one-off experiment
> results from the lessons, such as the 2.4 m tower and 18 of 90 drives.
> Each of those names the lesson it comes from.

You:

**Q10.7d** *Interview:* "What did this project teach you?"

> Determinism is a design property: it came almost free from one state
> struct, sorted pairs and a fixed step, and the one leak (MuJoCo's
> hidden solver state) was caught by a test. Measure before optimising:
> the profile said draw calls, not physics, and instancing gave 2.4×. A
> simple engine beside a real one turns "looks wrong" into numbers. And
> chaos is real: one tick's change can wedge a pipe, which is the argument
> for closed-loop control.

You:

## P10.8 README

**Q10.8a** Why does `results_tables.py` now write the tables into the
README as well as `docs/results.md`?

> So the two can't disagree. Both are filled from the same CSVs by the
> same code, and `--check` fails if either is edited by hand.

You:

**Q10.8b** How was the README's GIF kept to 424 KB?

> 15 pictures a second at 640 × 360, nearest-neighbour scaling so the
> pixel art stays crisp, a 128-colour palette, and no dithering: dithering
> adds noise that makes flat colours compress badly.

You:

**Q10.8c** What does the option check catch, and why do some options
need excluding?

> Any `--option` the README shows that `src/CommandLine.cpp` doesn't
> know, such as a renamed flag. The README also shows other programs'
> options (ctest's `--test-dir`, doctest's `--test-case`, `run_demo.sh
> --list`), so those are listed as exceptions.

You:

**Q10.8d** *Interview:* "I have two minutes. Show me your project."

> Open the README: the GIF shows a blade clearing a doorway with contacts
> drawn live. It's a C++20 simulator with our own spatial-hash and
> impulse engine plus MuJoCo behind one interface, deterministic replay
> verified by state hashes, benchmarks (500 objects at 2,200 frames a
> second) and sensor exports. The tables are measured, and the
> limitations section says honestly what the physics simplifies.

You:

## P10.9 License and CI

**Q10.9a** Why did the Linux build fail on `std::invalid_argument` when
the Mac build didn't?

> The test used it without including `<stdexcept>`. Apple's library
> headers happened to include it indirectly; GCC's don't. The fix is to
> include what you use, not to rely on other headers.

You:

**Q10.9b** Why does CI run `ctest -LE gpu`?

> The runners have no GPU, so the checks labelled `gpu` (anything that
> draws) can't run there. Everything else runs, including all the unit
> tests.

You:

**Q10.9c** What did running on Linux reveal about the jam scene's settling
time?

> The 14 s run "settled at 13.4 s" only because it ended in a quiet
> moment. Over longer runs a pipe on the wedged heap keeps rocking and
> waking (soft contacts let it creep): still moving at 18 s, last at rest
> at 29 s and 50 s in longer runs. The tables now report "still moving".

You:

**Q10.9d** *Interview:* "Why MIT, and what about the assets and
libraries?"

> MIT is short and lets anyone reuse the code with credit, the norm for a
> portfolio project. It covers our code and our own textures; the
> tileset art stays CC BY 4.0 with credit, and each library keeps its own
> license (MuJoCo Apache 2.0, GLFW zlib, the rest MIT or public domain),
> all compatible with MIT.

You:

## P10.10 Clean-machine check

**Q10.10a** Why does the check read the commands from the README instead
of keeping its own list?

> So it tests the README as it is. A separate list would drift: a command
> edited in the README would go untested.

You:

**Q10.10b** Why did the jam test pass in `scripts/build.sh` but fail in
`scripts/build.sh Release`?

> The optimised build rounds differently, and in that run a pipe on the
> wedged heap keeps rocking, so the scene is still moving at the end. The
> test required settling, which was only true in Debug.

You:

**Q10.10c** What went wrong after following the README's measuring
commands, and how was it fixed?

> Re-measuring rewrote the tables but not the numbers quoted in the
> technical report's prose, so the docs check failed. Those numbers now
> sit in markers that the same script fills in, and the benchmark script
> refreshes them.

You:

**Q10.10d** *Interview:* "How do you know someone else can build your
project?"

> I check it: a script clones the repository fresh and runs every command
> in the README, in order, and reports which worked. CI builds it on Linux
> and macOS on every push. The first clean run failed 3 of 27 commands,
> for real reasons that are now fixed.

You:
