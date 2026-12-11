"""Check the video pictures and scripts/make_video.sh (P10.3).

Usage: check_video.py <rubblesim executable> <repository> <folder>

  - --video draws one picture every ticks-per-second / fps ticks, from tick
    0 to the last, named frame_00000.png on;
  - each picture is exactly what --screenshot after the same ticks draws;
  - --panel adds the control panel to the pictures;
  - an fps that doesn't divide 120, or a folder that already holds
    pictures, is refused (exit 2);
  - make_video.sh turns a recording into an H.264 MP4 (1280 x 720, yuv420p,
    the right number of frames at the right rate), removes its pictures,
    and refuses bad input before running anything. Skipped without ffmpeg.
"""

import os
import pathlib
import re
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from png_reader import read_png  # noqa: E402

app = str(pathlib.Path(sys.argv[1]).resolve())
repo = pathlib.Path(sys.argv[2])
root = pathlib.Path(sys.argv[3]).resolve()
shutil.rmtree(root, ignore_errors=True)
root.mkdir(parents=True)
scenario = str(repo / "configs/stack_collapse.json")
failures = []


def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        failures.append(what)


def rubblesim(*args):
    return subprocess.run([app, *args], capture_output=True, text=True)


def ppm_rows(path):
    data = path.read_bytes()
    head = re.match(rb"P6\n(\d+) (\d+)\n255\n", data)
    width, height = int(head.group(1)), int(head.group(2))
    body = data[head.end():]
    return [body[3 * width * y:3 * width * (y + 1)] for y in range(height)]


def rgb_rows(png):
    width, height, channels, rows = read_png(png)
    if channels == 3:
        return rows
    return [bytes(b for i, b in enumerate(row) if i % 4 != 3) for row in rows]


# 12 ticks at 30 per second (every 4 ticks): pictures of ticks 0, 4, 8, 12.
plain = root / "plain"
result = rubblesim("--scenario", scenario, "--video", str(plain),
                   "--ticks", "12")
names = sorted(p.name for p in plain.glob("*"))
check(result.returncode == 0, "--video succeeds")
check(names == [f"frame_{i:05d}.png" for i in range(4)],
      f"4 pictures, frame_00000.png to frame_00003.png (got {names})")

# Picture 2 (tick 8) is the screenshot after 8 ticks, pixel for pixel.
shot = root / "tick8.ppm"
rubblesim("--scenario", scenario, "--screenshot", str(shot), "--ticks", "8")
check(rgb_rows(plain / "frame_00002.png") == ppm_rows(shot),
      "picture 2 is exactly the screenshot after 8 ticks")
check(rgb_rows(plain / "frame_00001.png") != ppm_rows(shot),
      "picture 1 differs from it (the pictures move)")

# --panel: the top-left corner holds the panel only with --panel.
panel = root / "panel"
rubblesim("--scenario", scenario, "--video", str(panel), "--ticks", "4",
          "--fps", "60", "--panel")
check(len(list(panel.glob("frame_*.png"))) == 3,
      "--fps 60: every 2 ticks, 3 pictures")
with_panel = rgb_rows(panel / "frame_00000.png")
without = rgb_rows(plain / "frame_00000.png")
check(with_panel[60][30 * 3:200 * 3] != without[60][30 * 3:200 * 3],
      "--panel draws the panel into the pictures")

# Refusals.
odd = rubblesim("--scenario", scenario, "--video", str(root / "odd"),
                "--ticks", "12", "--fps", "7")
check(odd.returncode == 2 and "--fps must divide" in odd.stderr,
      "--fps 7 is refused: it doesn't divide 120")
again = rubblesim("--scenario", scenario, "--video", str(plain),
                  "--ticks", "12")
check(again.returncode == 2 and "already holds pictures" in again.stderr,
      "a folder with pictures in it is refused")

# --camera (P10.4): a named preset, or exit 2 naming them all once each.
wrong = rubblesim("--scenario", scenario, "--camera", "nope",
                  "--video", str(root / "nope"), "--ticks", "4")
check(wrong.returncode == 2 and "side, top" in wrong.stderr and
      wrong.stderr.count("top") == 1,
      "--camera nope is refused, listing side and top once each")
top = root / "top"
rubblesim("--scenario", scenario, "--camera", "top", "--video", str(top),
          "--ticks", "0")
check(rgb_rows(top / "frame_00000.png") != without,
      "--camera top draws from another place")

# --panel-sections: the Timing section open changes the panel.
timing = root / "timing"
rubblesim("--scenario", scenario, "--video", str(timing), "--ticks", "4",
          "--fps", "60", "--panel", "--panel-sections", "timing")
check(rgb_rows(timing / "frame_00002.png")[200:400] !=
      rgb_rows(panel / "frame_00002.png")[200:400],
      "--panel-sections timing lays the panel out differently")

# make_video.sh, from a recording of 12 ticks.
env = dict(os.environ, RUBBLESIM_BIN=app, TMPDIR=str(root))


def make_video(*args, **extra):
    return subprocess.run(
        ["bash", str(repo / "scripts/make_video.sh"), *args],
        capture_output=True, text=True, env=dict(env, **extra))


for args, extra, what in [
        (["nope"], {}, "an unknown demo"),
        (["stack", str(root / "v.mov")], {}, "a video name without .mp4"),
        (["stack"], {"FPS": "7"}, "FPS=7")]:
    refused = make_video(*args, **extra)
    check(refused.returncode == 2 and refused.stderr.strip() != "",
          f"make_video.sh refuses {what}")

if shutil.which("ffmpeg") and shutil.which("ffprobe"):
    recording = root / "run.json"
    rubblesim("--scenario", scenario, "--headless", "--ticks", "12",
              "--record", str(recording))
    video = root / "videos/run.mp4"
    made = make_video(str(recording), str(video))
    print(made.stdout, made.stderr)
    check(made.returncode == 0 and video.is_file(), "make_video.sh succeeds")
    probe = subprocess.run(
        ["ffprobe", "-v", "error", "-select_streams", "v:0", "-count_frames",
         "-show_entries",
         "stream=codec_name,width,height,pix_fmt,r_frame_rate,nb_read_frames",
         "-of", "default=noprint_wrappers=1", str(video)],
        capture_output=True, text=True).stdout
    fields = dict(line.split("=", 1) for line in probe.split())
    check(fields == {"codec_name": "h264", "width": "1280", "height": "720",
                     "pix_fmt": "yuv420p", "r_frame_rate": "30/1",
                     "nb_read_frames": "4"},
          f"an H.264 MP4, 1280 x 720, 30 per second, 4 frames ({fields})")
    check(not list(root.glob("rubblesim_video.*")),
          "the pictures are removed afterwards")
else:
    print("skip make_video.sh: ffmpeg not found")

if failures:
    print(f"{len(failures)} check(s) failed")
    sys.exit(1)
print("all video checks passed")
