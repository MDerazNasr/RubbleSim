#!/usr/bin/env python3
"""Make RubbleSim's demo video (P10.4): about 75 seconds, silent, with
retro pixel captions, following the scope's 13-step script.

Usage: python3 scripts/make_demo_video.py [video.mp4]
       (default output/videos/rubblesim_demo.mp4)

Every shot is drawn offscreen by rubblesim --video, from a recording (or,
for the benchmark, its fixed scenario), so it is the real simulation,
frame for frame, and the whole video can be made again exactly. Pictures
go in a temporary folder; the recordings are kept beside the video
(<video>.recordings/).

Settings (environment variables):
  RUBBLESIM_BIN=path   use this rubblesim instead of building Release
  RUBBLESIM_PYTHON=... the Python the build uses (see scripts/build.sh)
  QUICK=1              a short low-quality version, for checking the cut
Needs ffmpeg and Pillow.

The shots, in order (the numbers are the scope's steps):
   1     title card
   2-4   blocked doorway: before, the push, the path opening
   5-6   the same run again in the contact-debug view, at half speed
   7-8   from above: the occupancy overlay and the floor map before/now
   9     stack collapse: contact graph and trails
   10    the replay: checkpoints match, scrubbing back, another camera
   11    the 500-object benchmark with the timing panel
   12    one exported frame: camera, depth, ids, floor map, contact heat
   13    the benchmark table and the closing claim
"""

import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
W, H, FPS = 1280, 720, 30
QUICK = bool(os.environ.get("QUICK"))

# The palette of the control panel and the cabin art.
INK = (230, 226, 214)
DIM = (150, 146, 136)
AMBER = (240, 176, 64)
PANEL = (20, 24, 32)
EDGE = (96, 74, 50)


def run(*args, **kw):
    return subprocess.run([str(a) for a in args], check=True, **kw)


def find_rubblesim():
    if os.environ.get("RUBBLESIM_BIN"):
        return pathlib.Path(os.environ["RUBBLESIM_BIN"]).resolve()
    print("==> Building the optimised version (build-release/)", flush=True)
    configure = ["cmake", "-S", ROOT, "-B", ROOT / "build-release",
                 "-DCMAKE_BUILD_TYPE=Release"]
    if os.environ.get("RUBBLESIM_PYTHON"):
        configure.append(
            f"-DRUBBLESIM_PYTHON_EXECUTABLE={os.environ['RUBBLESIM_PYTHON']}")
    run(*configure, stdout=subprocess.DEVNULL)
    run("cmake", "--build", ROOT / "build-release", "--target", "rubblesim",
        "-j", str(os.cpu_count() or 4), stdout=subprocess.DEVNULL)
    return ROOT / "build-release/rubblesim"


def pixel_font():
    """ProggyClean, the control panel's own 13-pixel font (MIT licence),
    from the ImGui sources CMake fetched."""
    for build in ("build-release", "build"):
        path = ROOT / build / "_deps/imgui-src/misc/fonts/ProggyClean.ttf"
        if path.is_file():
            return path
    sys.exit("ProggyClean.ttf not found: build once first (scripts/build.sh)")


# Size 16 in Pillow's units is the font's designed 13-pixel grid; at 13
# Pillow drops pixels (a "t" turns into a "z", full stops vanish).
FONT = ImageFont.truetype(str(pixel_font()), 16)


def pixel_text(text, scale, colour):
    """Text drawn at the font's own pixel size, with no smoothing, then
    blown up with square pixels: crisp retro lettering at any size."""
    left, top, right, bottom = FONT.getbbox(text)
    small = Image.new("L", (right - left + 2, 20), 0)
    draw = ImageDraw.Draw(small)
    draw.fontmode = "1"  # no anti-aliasing
    draw.text((1 - left, 0), text, font=FONT, fill=255)
    big = small.resize((small.width * scale, small.height * scale),
                       Image.NEAREST)
    out = Image.new("RGBA", big.size, colour + (0,))
    out.putalpha(big)
    return out


def framed_box(draw, box, fill=PANEL + (235,)):
    """A dark panel with a wooden two-pixel edge and an amber corner."""
    x0, y0, x1, y1 = box
    draw.rectangle(box, fill=fill)
    draw.rectangle(box, outline=EDGE + (255,), width=3)
    draw.rectangle((x0, y0, x0 + 8, y0 + 8), fill=AMBER + (255,))


def caption_png(text, step, path, left=40, scale=2):
    """A caption bar along the bottom, transparent elsewhere; `left` keeps
    it clear of the control panel. `scale`: the size of a font pixel."""
    image = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    lines = text.split("\n")
    line_height = 17 * scale
    height = 22 + line_height * len(lines)
    framed_box(draw, (left, H - 40 - height, W - 40, H - 40))
    if step:
        badge = pixel_text(step, scale, AMBER)
        image.alpha_composite(badge, (W - 60 - badge.width, H - 40 - height + 14))
    for i, line in enumerate(lines):
        image.alpha_composite(pixel_text(line, scale, INK),
                              (left + 24,
                               H - 40 - height + 14 + line_height * i))
    image.save(path)


def card_png(path, title=None, lines=(), table=None, picture=None,
             footer=None):
    """A full-screen card on the dark background."""
    image = Image.new("RGBA", (W, H), PANEL + (255,))
    draw = ImageDraw.Draw(image)
    framed_box(draw, (24, 24, W - 24, H - 24), fill=PANEL + (255,))
    y = 70
    if title:
        big = pixel_text(title, 8 if len(title) < 12 else 4, AMBER)
        image.alpha_composite(big, ((W - big.width) // 2, y))
        y += big.height + 30
    for line, scale, colour in lines:
        text = pixel_text(line, scale, colour)
        image.alpha_composite(text, ((W - text.width) // 2, y))
        y += text.height + 12
    if picture is not None:
        picture = picture.convert("RGBA")
        room = (W - 120, H - y - 90)
        picture.thumbnail(room, Image.LANCZOS)
        image.alpha_composite(picture, ((W - picture.width) // 2, y + 10))
    if table is not None:
        y += 20
        widths = [max(len(row[c]) for row in table)
                  for c in range(len(table[0]))]
        for r, row in enumerate(table):
            text = "  ".join(cell.rjust(widths[c]) for c, cell in
                             enumerate(row))
            line = pixel_text(text, 2, AMBER if r == 0 else INK)
            image.alpha_composite(line, ((W - line.width) // 2, y))
            y += line.height + (14 if r == 0 else 6)
    if footer:
        for i, line in enumerate(footer):
            text = pixel_text(line, 2, DIM)
            image.alpha_composite(
                text, ((W - text.width) // 2,
                       H - 70 - 34 * (len(footer) - 1 - i)))
    image.convert("RGB").save(path)


class Cut:
    """Shots encoded one by one with the same settings, then joined."""

    def __init__(self, work, app):
        self.work, self.app, self.shots = work, app, []
        self.crf = "30" if QUICK else "18"
        self.caption_scale = 2

    def _encode(self, inputs, filters, seconds, name):
        out = self.work / f"shot_{len(self.shots):02d}_{name}.mp4"
        run("ffmpeg", "-v", "error", "-y", *inputs,
            "-filter_complex", filters, "-map", "[v]",
            "-t", f"{seconds:.3f}", "-r", str(FPS),
            "-c:v", "libx264", "-preset", "medium", "-crf", self.crf,
            "-pix_fmt", "yuv420p", out)
        self.shots.append(out)
        print(f"    shot {len(self.shots):2d} {name}: {seconds:.1f} s",
              flush=True)

    def card(self, name, seconds, **card):
        png = self.work / f"card_{name}.png"
        card_png(png, **card)
        fade = min(0.4, seconds / 4)
        self._encode(["-loop", "1", "-framerate", str(FPS), "-i", png],
                     f"[0]format=rgb24,fade=in:d={fade},"
                     f"fade=out:st={seconds - fade}:d={fade}[v]",
                     seconds, name)

    def shot(self, name, recording, start, end, captions, speed=1.0,
             hold=0.0, reverse=None, options=(), scenario=None, zoom=None):
        """Simulated seconds start..end of a recording, played at `speed`
        (0.5: half speed). hold: freeze the first picture this long.
        reverse: then play the last this-many seconds backwards (a scrub).
        captions: (text, step, from, to) in the shot's own seconds.
        zoom: (x, y, width) of the picture to blow up to the full frame,
        16:9, before the captions go on."""
        picture_rate = int(round(FPS / speed))
        pictures = self.work / f"pictures_{name}"
        ticks = int(round(end * 120))
        if QUICK:
            options = (*options, "--pixel", "180")
        source = ["--scenario", scenario] if scenario else ["--replay",
                                                            recording]
        run(self.app, *source, "--video", pictures,
            "--fps", picture_rate, "--ticks", ticks, *options,
            stdout=subprocess.DEVNULL)
        first = int(round(start * picture_rate))
        count = int(round((end - start) * picture_rate)) + 1
        played = count / FPS
        seconds = hold + played + (reverse or 0.0)
        inputs = ["-framerate", str(FPS), "-start_number", str(first),
                  "-i", pictures / "frame_%05d.png"]
        chain = f"[0]trim=end_frame={count},setpts=PTS-STARTPTS"
        if hold:
            chain += f",tpad=start_mode=clone:start_duration={hold}"
        if reverse:
            # Play forward, then the last stretch backwards: a scrub.
            chain += (f",split[f][b];[b]trim=start={seconds - 2 * reverse}"
                      f",setpts=PTS-STARTPTS,reverse[r];[f][r]concat=n=2:v=1")
        if zoom:
            x, y, width = zoom
            chain += (f",crop={width}:{width * H // W}:{x}:{y},"
                      f"scale={W}:{H}:flags=lanczos")
        chain += ",format=rgba[s0]"
        filters = [chain]
        for i, (text, step, t0, t1) in enumerate(captions):
            png = self.work / f"caption_{name}_{i}.png"
            caption_png(text, step, png,
                        left=350 if "--panel" in options else 40,
                        scale=self.caption_scale)
            inputs += ["-i", png]
            filters.append(
                f"[s{i}][{i + 1}]overlay=0:0:enable='between(t,{t0},{t1})'"
                f"[s{i + 1}]")
        filters.append(f"[s{len(captions)}]format=yuv420p,"
                       f"fade=in:d=0.3,fade=out:st={seconds - 0.3}:d=0.3[v]")
        self._encode(inputs, ";".join(filters), seconds, name)
        shutil.rmtree(pictures)

    def join(self, video):
        listing = self.work / "shots.txt"
        listing.write_text("".join(f"file '{s}'\n" for s in self.shots))
        run("ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0",
            "-i", listing, "-c", "copy", "-movflags", "+faststart", video)


def benchmark_table():
    """The README's measured table (P8.7), as rows of text."""
    readme = (ROOT / "README.md").read_text()
    block = readme.split("<!-- benchmark-table:start -->")[1].split(
        "<!-- benchmark-table:end -->")[0]
    rows = [[c.strip() for c in line.strip().strip("|").split("|")]
            for line in block.splitlines() if line.startswith("| ")]
    keep = [0, 1, 3, 4, 6]  # objects, step, frame p50, p95, fps
    header = ["Objects", "Sim step", "Frame p50", "p95", "Drawn FPS"]
    return [header] + [[row[c] for c in keep] for row in rows[2:]]


def export_sheet(app, work, recording):
    """One exported frame's five pictures side by side (P9.9 layout)."""
    out = work / "export"
    run(app, "--replay", recording, "--export-frame", 600, "--output", out,
        stdout=subprocess.DEVNULL)
    frames = out / "scenario_0001/frames"
    sys.path.insert(0, str(ROOT / "tests"))
    from png_reader import read_png16  # 16-bit greyscale reader (P9.9)

    def grey16(path, colour):
        width, height, rows = read_png16(path)
        image = Image.new("RGB", (width, height))
        pixels = image.load()
        nonzero = [v for row in rows for v in row if v] or [1]
        lo, hi = min(nonzero), max(nonzero)
        for y, row in enumerate(rows):
            for x, v in enumerate(row):
                pixels[x, y] = colour(v, lo, hi)
        return image

    def depth(v, lo, hi):
        g = 0 if v == 0 else int(255 - 200 * (v - lo) / max(hi - lo, 1))
        return (g, g, g)

    def ids(v, lo, hi):
        if v == 0:
            return (0, 0, 0)
        return ((v * 97) % 200 + 55, (v * 57) % 200 + 55, (v * 31) % 200 + 55)

    tiles = [
        ("camera", Image.open(frames / "rgb/frame_0600.png").convert("RGB")),
        ("depth", grey16(frames / "depth/frame_0600.png", depth)),
        ("object ids", grey16(frames / "object_id/frame_0600.png", ids)),
        ("occupancy", Image.open(frames / "occupancy/frame_0600.png")
         .convert("RGB").resize((240, 240), Image.NEAREST)),
        ("contact heat", Image.open(
            frames / "contact_heatmap/frame_0600.png").convert("RGB")
         .resize((240, 240), Image.NEAREST)),
    ]
    sheet = Image.new("RGB", (2 * 400 + 3 * 250 + 60, 330), PANEL)
    x = 10
    for label, tile in tiles:
        tile = tile.copy()
        tile.thumbnail((400 if tile.width > tile.height else 240, 240))
        sheet.paste(tile, (x, 60))
        sheet.paste(pixel_text(label, 2, INK).convert("RGB"), (x, 20),
                    pixel_text(label, 2, INK))
        x += tile.width + 14
    return sheet.crop((0, 0, x, 330))


def main():
    if not shutil.which("ffmpeg"):
        sys.exit("ffmpeg not found (brew install ffmpeg)")
    video = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else
                         ROOT / "output/videos/rubblesim_demo.mp4").resolve()
    if video.suffix != ".mp4":
        sys.exit(f"the video's name must end in .mp4, got {video}")
    app = find_rubblesim()
    video.parent.mkdir(parents=True, exist_ok=True)
    kept = video.with_suffix(".recordings")
    kept.mkdir(exist_ok=True)
    os.chdir(ROOT)

    with tempfile.TemporaryDirectory(prefix="rubblesim_demo_") as tmp:
        work = pathlib.Path(tmp)
        print("==> Recording the runs", flush=True)
        recordings = {}
        for name, config, extra in [
                ("doorway", "configs/blocked_doorway.json", []),
                ("stack", "configs/stack_collapse.json", [])]:
            recordings[name] = kept / f"{name}.json"
            run(app, "--scenario", config, "--headless", "--record",
                recordings[name], *extra, stdout=subprocess.DEVNULL)
        doorway, stack = recordings["doorway"], recordings["stack"]

        print("==> Drawing the shots", flush=True)
        cut = Cut(work, app)
        cut.card("title", 5.0, title="RUBBLESIM", lines=[
            ("Real-time C++ robot-debris simulation", 3, INK),
            ("", 1, INK),
            ("contact debugging - deterministic replay -", 2, DIM),
            ("profiling - synthetic sensor-map export", 2, DIM)],
            footer=["C++20 - OpenGL 3.3 - own collision engine + MuJoCo"])
        cut.shot("doorway", doorway, 0.0, 7.5, hold=1.5, captions=[
            ("Blocked doorway: rubble fills the only way through", "2/13",
             0.0, 2.6),
            ("The robot's blade drives into the debris", "3/13", 2.6, 4.8),
            ("Debris slides, tips and jams; pushing in at an angle\n"
             "from each side opens the path", "4/13", 4.8, 9.0)])
        cut.shot("debug", doorway, 0.4, 6.4, speed=0.5,
                 options=["--camera", "doorway", "--show", "debug",
                          "--show", "grid", "--hide", "labels",
                          "--hide", "trails"],
                 captions=[
                     ("Contact debug view, at half speed", "5/13", 0.0, 3.5),
                     ("Contact points and normals, bounding boxes,\n"
                      "velocity arrows and the contact graph", "6/13",
                      3.5, 8.5),
                     ("Broadphase: the spatial-hash cells each object\n"
                      "touches (only pairs sharing a cell are tested)",
                      "6/13", 8.5, 12.0)])
        cut.shot("occupancy", doorway, 0.0, 7.5, speed=1.0,
                 options=["--camera", "top", "--show", "occupancy",
                          "--panel"],
                 captions=[
                     ("From above: the occupancy grid, 10 cm cells", "7/13",
                      0.0, 3.5),
                     ("Floor map, start and now: the doorway passage\n"
                      "goes from 53% to 100% free", "8/13", 3.5, 7.6)])
        cut.shot("stack", stack, 1.0, 9.0,
                 options=["--show", "graph", "--show", "trails",
                          "--show", "contacts"],
                 captions=[
                     ("Unstable stack: one gentle push", "9/13", 0.0, 2.5),
                     ("A chain reaction: contact graph (who touches whom),\n"
                      "trajectories and contacts", "9/13", 2.5, 8.1)])
        cut.shot("replay", stack, 0.0, 5.0, reverse=2.0,
                 options=["--panel"],
                 captions=[
                     ("Deterministic replay: the same seed and commands\n"
                      "give the same motion; every checkpoint matches",
                      "10/13", 0.0, 5.0),
                     ("Scrub the timeline back", "10/13", 5.0, 7.1)])
        cut.shot("camera", stack, 5.0, 8.0,
                 options=["--camera", "top", "--panel"],
                 captions=[("Same replay, another camera", "10/13", 0.0,
                            3.1)])
        # Run straight from the scenario (it has no randomness in its
        # commands), with only the panel's Timing section open: the frame
        # is a picture's four steps and its drawing.
        cut.shot("benchmark", None, 1.0, 7.0,
                 scenario="configs/bench_500.json",
                 options=["--panel", "--panel-sections", "timing",
                          "--show", "contacts"],
                 captions=[
                     ("Benchmark: 500 objects. FPS, frame time, broadphase\n"
                      "and render time, contact pairs", "11/13", 0.0, 6.1)])
        cut.card("export", 7.0, title="SENSOR EXPORT", lines=[
            ("One exported frame (tick 600 of the doorway run)", 2, INK)],
            picture=export_sheet(app, work, doorway),
            footer=["rgb/ depth/ object_id/ occupancy/ contact_heatmap/",
                    "poses/ contacts/ metadata.json replay.json "
                    "benchmark.csv"])
        cut.card("end", 9.0, title="MEASURED", lines=[
            ("Apple M4, optimised build", 2, DIM)],
            table=benchmark_table(),
            footer=["Real-time C++ robot-debris simulation with contact",
                    "debugging, deterministic replay, profiling, and",
                    "synthetic map export."])
        print("==> Joining", flush=True)
        cut.join(video)

    seconds = float(subprocess.run(
        ["ffprobe", "-v", "error", "-show_entries", "format=duration",
         "-of", "csv=p=0", video], capture_output=True, text=True,
        check=True).stdout)
    print(f"==> Saved {video} ({seconds:.1f} s, "
          f"{video.stat().st_size // 1024} KB); recordings in {kept}")


if __name__ == "__main__":
    main()
