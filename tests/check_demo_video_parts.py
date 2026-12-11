"""Check the parts of scripts/make_demo_video.py that can go wrong quietly
(P10.4). The whole video takes a minute in the fast build, so it isn't made
here; these are its pieces.

Usage: check_demo_video_parts.py <repository>

  - the pixel font draws every letter apart: "t" isn't "z", and a full
    stop shows (at Pillow's size 13 both went wrong);
  - the closing table comes from the README: a header and the four
    benchmark sizes, five columns each, no Markdown separator row;
  - a caption bar is drawn at the bottom, clear of the panel when asked,
    and is see-through above it.

Needs Pillow; if this Python lacks it, the python3 on PATH is tried, else
the check is skipped (exit 77).
"""

import os
import pathlib
import shutil
import subprocess
import sys

try:
    from PIL import Image
except ImportError:
    other = shutil.which("python3")
    if other and os.environ.get("RUBBLESIM_REEXEC") != "1" and \
            subprocess.run([other, "-c", "import PIL"],
                           capture_output=True).returncode == 0:
        sys.exit(subprocess.run([other, *sys.argv],
                                env=dict(os.environ,
                                         RUBBLESIM_REEXEC="1")).returncode)
    print("skip: Pillow not found")
    sys.exit(77)

repo = pathlib.Path(sys.argv[1]).resolve()
sys.dont_write_bytecode = True  # no __pycache__ left in scripts/
sys.path.insert(0, str(repo / "scripts"))
import make_demo_video as demo  # noqa: E402

failures = []


def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        failures.append(what)


def ink(image):
    return bytes(image.getchannel("A").tobytes())


t, z = demo.pixel_text("t", 1, demo.INK), demo.pixel_text("z", 1, demo.INK)
check(ink(t) != ink(z), "the pixel font draws t and z differently")
dot = demo.pixel_text(".", 1, demo.INK)
check(any(ink(dot)), "a full stop leaves pixels")
big = demo.pixel_text("RubbleSim", 3, demo.INK)
small = demo.pixel_text("RubbleSim", 1, demo.INK)
check(big.size == (small.width * 3, small.height * 3),
      "scaling makes square pixels (3x each way)")
check(set(ink(big)) <= {0, 255}, "no smoothing: every pixel on or off")

table = demo.benchmark_table()
check(len(table) == 5 and all(len(row) == 5 for row in table),
      f"the table: a header and 4 sizes, 5 columns ({len(table)} rows)")
check([row[0] for row in table[1:]] == ["50", "100", "250", "500"],
      "the rows are the benchmark sizes, without the separator row")

folder = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else \
    repo / "build/tests/demo_video_parts"
folder.mkdir(parents=True, exist_ok=True)
for left in (40, 350):
    path = folder / f"caption_{left}.png"
    demo.caption_png("Two lines\nof caption", "5/13", path, left=left)
    image = Image.open(path)
    alpha = image.getchannel("A")
    check(image.size == (demo.W, demo.H), f"caption ({left}): full frame")
    check(alpha.getpixel((demo.W // 2, 100)) == 0,
          f"caption ({left}): see-through above the bar")
    check(alpha.getpixel((demo.W // 2, demo.H - 60)) > 0,
          f"caption ({left}): the bar near the bottom")
    check(alpha.getpixel((left - 10, demo.H - 60)) == 0,
          f"caption ({left}): nothing left of x = {left}")

if failures:
    print(f"{len(failures)} check(s) failed")
    sys.exit(1)
print("all demo video part checks passed")
