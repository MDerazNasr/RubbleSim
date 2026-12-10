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
