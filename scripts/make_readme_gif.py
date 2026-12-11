#!/usr/bin/env python3
"""Make the README's opening GIF: what the robot can do, in under a minute.

Usage: python3 scripts/make_readme_gif.py [out.gif]
       (default docs/media/rubblesim.gif)

Each shot is the real simulation drawn offscreen by rubblesim --video from
a scenario's own scripted drive (or a recording of one), with a one-line
caption. The shots are cut like the demo video (scripts/make_demo_video.py,
whose helpers this uses), then turned into a GIF with a shared palette.

Settings: RUBBLESIM_BIN, RUBBLESIM_PYTHON as for make_demo_video.py;
WIDTH (default 640) and GIF_FPS (default 12). Needs ffmpeg and Pillow.
"""

import os
import pathlib
import re
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True  # no scripts/__pycache__
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import make_demo_video as video  # noqa: E402

ROOT = video.ROOT
WIDTH = int(os.environ.get("WIDTH", "640"))
GIF_FPS = int(os.environ.get("GIF_FPS", "12"))

# A drive for the everyday-objects room, which has none of its own (it is
# for driving yourself): through the balls, then across into the barrels.
OBJECTS_DRIVE = """
  "drive": [
    { "at": 0.0, "move": [0, -1] },
    { "at": 1.6, "move": [0, 1] },
    { "at": 2.2, "move": [-0.7, -0.7] },
    { "at": 3.6, "move": [0, 0] }
  ],
  "run_seconds": 7,
"""


def driven_objects(work):
    """configs/everyday_objects.json with OBJECTS_DRIVE added."""
    text = (ROOT / "configs/everyday_objects.json").read_text()
    text = re.sub(r"^\{\n", "{\n" + OBJECTS_DRIVE, text, count=1, flags=re.M)
    path = work / "everyday_objects_driven.json"
    path.write_text(text)
    return path


def main():
    out = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else
                       ROOT / "docs/media/rubblesim.gif").resolve()
    app = video.find_rubblesim()
    os.chdir(ROOT)
    with tempfile.TemporaryDirectory(prefix="rubblesim_gif_") as tmp:
        work = pathlib.Path(tmp)
        doorway = work / "doorway.json"
        video.run(app, "--scenario", "configs/blocked_doorway.json",
                  "--headless", "--record", doorway,
                  stdout=subprocess.DEVNULL)

        cut = video.Cut(work, app)
        cut.caption_scale = 3  # readable at half size

        def one(text, seconds):
            return [(text, "", 0.0, seconds + 1.0)]

        cut.shot("doorway", doorway, 0.0, 7.5, zoom=(180, 40, 960),
                 captions=one(
            "Clearing a blocked doorway", 7.5))
        cut.shot("objects", None, 0.0, 6.0,
                 scenario=driven_objects(work), zoom=(420, 60, 960),
                 captions=one(
                     "Balls roll, barrels tip, crates slide", 6.0))
        cut.shot("stack", None, 1.0, 7.0,
                 scenario="configs/stack_collapse.json", zoom=(240, 60, 960),
                 captions=one("One push topples a stack", 6.0))
        cut.shot("jam", None, 0.5, 6.5,
                 scenario="configs/pipe_plank_jam.json", zoom=(200, 60, 960),
                 captions=one("Pipes and planks wedge in a gap", 6.0))
        cut.shot("narrow", None, 0.5, 5.5,
                 scenario="configs/narrow_path.json", zoom=(140, 100, 960),
                 captions=one("Clutter jams in a corridor", 5.0))
        cut.shot("debug", doorway, 2.6, 5.6, speed=0.5,
                 options=["--camera", "doorway", "--show", "debug",
                          "--hide", "labels", "--hide", "trails"],
                 captions=one("Debug view: contacts, forces, velocities",
                              6.0))
        cut.shot("occupancy", doorway, 0.0, 7.5,
                 options=["--camera", "top", "--show", "occupancy"],
                 captions=one("Floor map: green = cleared by the robot",
                              7.5))
        cut.shot("replay", doorway, 3.0, 6.0, reverse=2.0,
                 options=["--panel", "--panel-sections", "replay"],
                 captions=one("Replays bit for bit; scrub back", 5.0))

        joined = work / "showcase.mp4"
        cut.join(joined)
        scale = f"fps={GIF_FPS},scale={WIDTH}:-1:flags=lanczos"
        palette = work / "palette.png"
        video.run("ffmpeg", "-v", "error", "-y", "-i", joined, "-vf",
                  f"{scale},palettegen=max_colors=128:stats_mode=diff",
                  palette)
        out.parent.mkdir(parents=True, exist_ok=True)
        video.run("ffmpeg", "-v", "error", "-y", "-i", joined, "-i", palette,
                  "-lavfi",
                  f"{scale}[x];[x][1:v]paletteuse=dither=none:"
                  "diff_mode=rectangle", out)
    print(f"{out}: {out.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
