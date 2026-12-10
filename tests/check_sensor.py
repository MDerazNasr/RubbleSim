"""Check the sensor camera (P9.1).

Usage: check_sensor.py <rubblesim executable> <scenario> <folder>

tests/data/sensor.json: a red crate at the point the sensor looks at, a
blue one to its right, and a 320 x 200 sensor. Taking a 1280 x 720
screenshot with --sensor must also save the sensor's own image: its size,
not the window's; the red crate in the middle, the blue one to the right;
and none of the debug drawing, the floor grid or the pixel look, so the
sensor image is the same whatever the window shows. A .png name (P9.2)
saves the same pixels as a PNG, the right way up: background at the top,
floor at the bottom.
"""

import pathlib
import subprocess
import sys

app, scenario, folder = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
folder.mkdir(parents=True, exist_ok=True)


def shoot(name, *extra):
    sensor = folder / f"{name}.ppm"
    subprocess.run([app, "--scenario", scenario, "--screenshot",
                    str(folder / "window.ppm"), "--sensor", str(sensor),
                    *extra], check=True, capture_output=True)
    with open(sensor, "rb") as file:
        assert file.readline() == b"P6\n"
        width, height = map(int, file.readline().split())
        file.readline()
        return width, height, file.read()


def pixel(image, x, y):
    width, _, data = image
    at = (y * width + x) * 3
    return tuple(data[at:at + 3])


failures = []
plain = shoot("plain")
width, height, _ = plain
if (width, height) != (320, 200):
    failures.append(f"sensor image {width} x {height}, expected 320 x 200")
centre = pixel(plain, width // 2, height // 2)
if not (centre[0] > 100 and centre[1] < 50 and centre[2] < 50):
    failures.append(f"centre {centre} isn't the red crate")
blue = [x for x in range(width // 2, width)
        if (lambda p: p[2] > 100 and p[0] < 60)(pixel(plain, x, height // 2))]
print(f"centre {centre}; blue from x = {blue[0] if blue else None}")
if not blue:
    failures.append("no blue crate to the right of centre")
if any((lambda p: p[2] > 100 and p[0] < 60)(pixel(plain, x, height // 2))
       for x in range(0, width // 2)):
    failures.append("blue on the left: the image is mirrored")
# The window's settings don't reach the sensor.
for extra in (["--show", "grid", "--show", "bounds", "--show", "contacts"],
              ["--pixel", "120"], ["--view", "90", "60", "3"]):
    if shoot("other", *extra)[2] != plain[2]:
        failures.append(f"the sensor image changed with {' '.join(extra)}")

# P9.2: the PNG holds the PPM's pixels, top row first. (Read with the
# standard library: the tests' Python may not have Pillow.)
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from png_reader import read_png  # noqa: E402

png = folder / "plain.png"
subprocess.run([app, "--scenario", scenario, "--screenshot",
                str(folder / "window.ppm"), "--sensor", str(png)],
               check=True, capture_output=True)
try:
    pw, ph, channels, rows = read_png(png)
except ValueError as error:
    failures.append(str(error))
else:
    if (pw, ph) != (width, height):
        failures.append(f"PNG is {pw} x {ph}")
    rgb = b"".join(bytes(row[i] for i in range(len(row)) if i % channels < 3)
                   for row in rows)
    if rgb != plain[2]:
        failures.append("the PNG's pixels differ from the PPM's")
    middle = (width // 2) * channels
    top = tuple(rows[0][middle:middle + 3])
    bottom = tuple(rows[-1][middle:middle + 3])
    print(f"PNG top {top}, bottom {bottom}")
    if not (sum(top) < 90 and sum(bottom) > sum(top) + 30):
        failures.append(f"PNG upside down? top {top}, bottom {bottom}")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("sensor OK")
