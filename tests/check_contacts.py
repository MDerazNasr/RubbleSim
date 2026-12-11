"""Draw two stacked crates offscreen after a few steps and check that the
contact between them is drawn (P5.3), with its contact-graph line (P5.6),
listed in the control panel (P5.6), and that the crates' ids are labelled
(P5.7).

Usage: check_contacts.py <rubblesim executable> <scenario> <output.ppm>

The camera looks straight at the crates from the front (yaw 0, pitch 0, 4 m
from (1, 0.6, 0)), so the contact point, at the centre of the face the crates
share, is at the middle of the picture. It is inside the crates: it only shows
if contacts are drawn on top. The top crate weighs 20 kg, so the bottom one
pushes up on it with 20 * 9.81 / 120 = 1.64 N s each step; the arrow is
0.05 + 0.1 * sqrt(1.64) = 0.18 m long and points up (along the normal).
The contact-graph line runs from the bottom crate's centre (y = 0.3) through
the contact to the top crate's (y = 0.9).
"""

import math
import subprocess
import sys

app, scenario, image = sys.argv[1:]
subprocess.run([app, "--scenario", scenario, "--show", "debug", "--screenshot", image, "--ticks", "30"],
               check=True)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()

TARGET = (1.0, 0.6, 0.0)
DISTANCE = 4.0
FOV = math.radians(60.0)
ORANGE = (255, 140, 26)  # the normal arrow
WHITE = (255, 255, 255)  # the contact point's cross
LAVENDER = (217, 179, 255)  # contact-graph lines


def project(point):
    # Yaw 0, pitch 0: the camera sits on +z looking towards -z.
    x, y, z = (p - t for p, t in zip(point, TARGET))
    scale = height / 2 / math.tan(FOV / 2) / (DISTANCE - z)
    return int(width / 2 + x * scale), int(height / 2 - y * scale)


def colour_near(point, colour):
    """True if the colour is within one pixel of the point's projection."""
    px, py = project(point)
    for y in range(py - 1, py + 2):
        for x in range(px - 1, px + 2):
            start = (y * width + x) * 3
            if all(abs(a - e) <= 2 for a, e in zip(data[start : start + 3], colour)):
                return True
    return False


x, top_of_bottom_crate, z = 1.0, 0.6, 0.0
assert colour_near((x + 0.02, top_of_bottom_crate, z), WHITE), "no contact cross"
assert colour_near((x, top_of_bottom_crate + 0.10, z), ORANGE), \
    "no arrow above the contact (hidden inside the crate, or too short)"
assert not colour_near((x, top_of_bottom_crate - 0.10, z), ORANGE), \
    "the arrow points down: the normal is flipped"
assert not colour_near((x, top_of_bottom_crate + 0.30, z), ORANGE), \
    "the arrow is too long for the contact's strength"
assert colour_near((x, top_of_bottom_crate - 0.15, z), LAVENDER), \
    "no contact-graph line from the bottom crate's centre"
assert colour_near((x, top_of_bottom_crate + 0.25, z), LAVENDER), \
    "no contact-graph line to the top crate's centre"
assert not colour_near((x, top_of_bottom_crate + 0.45, z), LAVENDER), \
    "the contact-graph line runs past the top crate's centre"

# The same frame with the control panel: with a contact, the panel shows the
# open "Contact list" header (ImGui's blue, under the contact count) and the
# table's header row below it. Without contacts neither is there.
subprocess.run([app, "--scenario", scenario, "--show", "debug", "--panel", "--expand-panel", "--screenshot", image,
                "--ticks", "30"], check=True)
with open(image, "rb") as file:
    for _ in range(3):
        file.readline()
    data = file.read()


def pixel(px, py):
    start = (py * width + px) * 3
    return tuple(data[start : start + 3])


def near(actual, expected, tolerance=6):
    return all(abs(a - e) <= tolerance for a, e in zip(actual, expected))


assert near(pixel(200, 185), (31, 58, 89)), \
    f"no contact list header in the panel: {pixel(200, 185)}"
assert near(pixel(200, 202), (48, 48, 51)), \
    f"no contact table header row: {pixel(200, 202)}"

# Object ids (P5.7): the top crate's label sits just above the top of its
# bounds at the centre, (1, 1.2, 0): its id in the awake green on a dark box,
# in the rows 9 to 16 above that point. (Nearer rows would also catch the
# green top edge of the crate's front face.) With no label, there is only sky.
label_x, label_y = project((x, 1.2, z))
region = [pixel(px, py) for py in range(label_y - 16, label_y - 8)
          for px in range(label_x - 8, label_x + 9)]
green = sum(near(p, (76, 255, 102), 2) for p in region)
dark = sum(near(p, (12, 15, 19), 4) for p in region)
assert green >= 5, f"no id label above the top crate ({green} green pixels)"
assert dark >= 20, f"no dark box behind the id label ({dark} dark pixels)"

# With the labels overlay hidden (P5.9), no label.
subprocess.run([app, "--scenario", scenario, "--show", "debug", "--panel", "--expand-panel", "--hide", "labels",
                "--screenshot", image, "--ticks", "30"], check=True)
with open(image, "rb") as file:
    for _ in range(3):
        file.readline()
    data = file.read()
region = [pixel(px, py) for py in range(label_y - 16, label_y - 8)
          for px in range(label_x - 8, label_x + 9)]
assert not any(near(p, (76, 255, 102), 2) for p in region), \
    "--hide labels left the id label"
print("Contacts look right")
