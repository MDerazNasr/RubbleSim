"""Check the sensor's live view and frustum in the app (P9.10).

Usage: check_sensor_view.py <rubblesim executable> <configs dir> <folder>

Draws the blocked doorway at tick 300 with the panel and the sensor window
in each mode, saving the same moment's sensor exports in the same run.
Then:
  - the window's picture (where the app says it put it) matches the
    exported picture, depth preview and ID preview, sampled the way the
    window scales them (nearest texel);
  - the contacts view is the camera's picture plus red-orange marks;
  - with --show sensor, the frustum's magenta lines appear in the main
    view, and without it they don't.
"""

import pathlib
import re
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from png_reader import read_png  # noqa: E402

app, configs, folder = sys.argv[1], pathlib.Path(sys.argv[2]), \
    pathlib.Path(sys.argv[3])
folder.mkdir(parents=True, exist_ok=True)
scenario = str(configs / "blocked_doorway.json")
failures = []


def read_ppm(path):
    data = path.read_bytes()
    head = re.match(rb"P6\n(\d+) (\d+)\n255\n", data)
    width, height = int(head.group(1)), int(head.group(2))
    body = data[head.end():]
    return width, lambda x, y: tuple(body[3 * (y * width + x):
                                          3 * (y * width + x) + 3])


def shot(name, *extra):
    out = folder / f"{name}.ppm"
    result = subprocess.run([app, "--scenario", scenario, "--screenshot",
                             str(out), "--ticks", "300", *extra],
                            check=True, capture_output=True, text=True)
    return out, result.stdout


def window_picture(stdout):
    found = re.search(r"^sensor view (\w+) at (\d+) (\d+), (\d+) x (\d+)$",
                      stdout, re.M)
    return found and tuple(int(v) for v in found.groups()[1:])


def png_pixels(path):
    width, height, channels, rows = read_png(path)
    return width, height, lambda x, y: tuple(
        rows[y][channels * x:channels * x + 3])


ORANGE = (255, 80, 30)
counts = {}
for mode, export in (("camera", "rgb.png"), ("depth", "d.preview.png"),
                     ("ids", "i.preview.png"), ("contacts", "rgb.png")):
    path, out = shot(mode, "--panel", "--sensor-view", mode, "--sensor",
                     str(folder / "rgb.png"), "--depth",
                     str(folder / "d.pgm"), "--ids", str(folder / "i.pgm"))
    rect = window_picture(out)
    if not rect:
        failures.append(f"{mode}: the app didn't report the sensor window")
        continue
    x0, y0, w, h = rect
    _, shown = read_ppm(path)
    ew, eh, exported = png_pixels(folder / export)
    if (w, h) != (400, round(400 * eh / ew)):
        failures.append(f"{mode}: window picture {w} x {h}, expected 400 "
                        f"wide in the sensor's {ew} x {eh} shape")
    same = total = orange = 0
    for gy in range(1, 60):
        for gx in range(1, 80):
            # The centre of a window pixel and the texel it samples.
            x, y = gx * w // 80, gy * h // 60
            ex, ey = (2 * x + 1) * ew // (2 * w), (2 * y + 1) * eh // (2 * h)
            a, b = shown(x0 + x, y0 + y), exported(ex, ey)
            total += 1
            same += max(abs(p - q) for p, q in zip(a, b)) <= 3
    for y in range(h):
        for x in range(w):
            orange += max(abs(p - q)
                          for p, q in zip(shown(x0 + x, y0 + y), ORANGE)) <= 3
    counts[mode] = orange
    share = same / total
    if mode != "contacts" and share < 0.97:
        failures.append(f"{mode}: only {share:.0%} of the window matches "
                        f"{export}")
    if mode == "contacts" and not 0.80 <= share < 1.0:
        failures.append(f"contacts: {share:.0%} matches the camera picture; "
                        "expected most of it, but not all (the marks)")
if counts.get("contacts", 0) < 30 or counts.get("camera", 1) > 0:
    failures.append(f"contact marks: {counts.get('contacts')} red-orange "
                    f"pixels with contacts, {counts.get('camera')} without")

# The frustum in the main view: magenta, only when the overlay is on.
MAGENTA = (255, 89, 217)


def magenta_pixels(path):
    width, pixel = read_ppm(path)
    return sum(max(abs(p - q) for p, q in zip(pixel(x, y), MAGENTA)) <= 4
               for y in range(0, 720, 2) for x in range(0, width, 2))


view = ("--view", "60", "25", "26")
with_frustum = magenta_pixels(shot("frustum", "--show", "sensor", *view)[0])
without = magenta_pixels(shot("no_frustum", *view)[0])
if with_frustum < 200 or without > 0:
    failures.append(f"frustum: {with_frustum} magenta samples with the "
                    f"overlay, {without} without")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print(f"sensor view ok: window matches the exports in every mode; "
      f"{counts['contacts']} contact-mark pixels; frustum {with_frustum} "
      "magenta samples")
