"""Check the pixel look (P7.9): the picture is made of crisp square blocks.

Usage: check_pixel.py <rubblesim executable> <scenario> <output.ppm>

At 1280 x 720 with 240 rows each small pixel becomes a 3 x 3 block, and
with 144 rows a 5 x 5 one; with --pixel 0 (off) the picture is smooth, not
blocky. Also checks the pixel picture shows the same scene (similar average
colour, not blank) and that the control panel is still drawn sharp on top.
"""

import subprocess
import sys

app, scenario, image = sys.argv[1:]


def shoot(*extra):
    subprocess.run([app, "--scenario", scenario, "--screenshot", image,
                    "--hide", "bounds", "--hide", "axes", *extra],
                   check=True, capture_output=True)
    with open(image, "rb") as file:
        assert file.readline() == b"P6\n"
        width, height = map(int, file.readline().split())
        file.readline()
        return width, height, file.read()


def inside_changes(picture, block, x0=0, x1=None):
    """Of the places where a pixel differs from the one below it (in columns
    x0..x1), the share that fall inside a block of `block` rows rather than
    on the line between two blocks. The height is a whole number of blocks,
    so the lines are every `block` rows. Scaled-up pixels change only on the
    lines (near 0); a smooth picture changes anywhere (about 1 - 1/block)."""
    width, height, data = picture
    x1 = x1 or width
    inside = total = 0
    for y in range(height - 1):
        on_line = (y + 1) % block == 0
        row, below = y * width * 3, (y + 1) * width * 3
        for x in range(x0, x1):
            if data[row + x * 3:row + x * 3 + 3] != \
                    data[below + x * 3:below + x * 3 + 3]:
                total += 1
                inside += not on_line
    return inside / max(total, 1)


def average(picture):
    width, height, data = picture
    return [sum(data[c::3]) / (width * height) for c in range(3)]


failures = []
pixel = shoot("--pixel", "240")
smooth = shoot("--pixel", "0")
coarse = shoot("--pixel", "144")
assert pixel[:2] == (1280, 720), pixel[:2]

pixel_inside = inside_changes(pixel, 3)
smooth_inside = inside_changes(smooth, 3)
coarse_inside = inside_changes(coarse, 5)
print(f"changes inside 3-row blocks: pixel look {pixel_inside:.1%}, "
      f"off {smooth_inside:.1%}; inside 5-row blocks at 144 rows "
      f"{coarse_inside:.1%}")
if pixel_inside > 0.02:
    failures.append(f"pixel look not blocky: {pixel_inside:.1%} of changes "
                    "inside blocks")
if coarse_inside > 0.02:
    failures.append(f"144 rows not blocky: {coarse_inside:.1%}")
if smooth_inside < 0.4:
    failures.append(f"--pixel 0 looks blocky: {smooth_inside:.1%}")

a, b = average(pixel), average(smooth)
print("average colour: pixel", [round(v) for v in a],
      "full", [round(v) for v in b])
if any(abs(x - y) > 12 for x, y in zip(a, b)):
    failures.append(f"the pixel picture isn't the same scene: {a} vs {b}")
if max(a) < 30:
    failures.append("the pixel picture is blank")

# The panel (top left) is drawn after scaling, at full resolution: its text
# is finer than 3-pixel blocks.
panel = shoot("--pixel", "240", "--panel")
panel_inside = inside_changes(panel, 3, 0, 300)
print(f"panel area changes inside blocks: {panel_inside:.1%}")
if panel_inside < 0.3:
    failures.append("the panel is drawn blocky: it should be sharp")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("pixel look OK")
