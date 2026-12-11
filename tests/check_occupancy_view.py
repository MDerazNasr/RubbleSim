"""Check the floor map is shown (P7.10): on the floor and in the panel.

Usage: check_occupancy_view.py <rubblesim executable> <scenario> <output.ppm>

The scenario's demo drive pushes rubble. Seen from above with overlay 9
(occupancy) on, the floor shows the map's colours exactly (debug lines
aren't lit): occupied orange at the start but no cleared green; green once
the robot has pushed something off its starting cells; none of either with
the overlay off. With --panel, the panel's "Start" and "Now" pictures show
the same colours: green only in "Now".
"""

import subprocess
import sys

app, scenario, image = sys.argv[1:]
OCCUPIED, CLEARED = (214, 128, 52), (90, 220, 110)
HIDE = ["--hide", "bounds", "--hide", "axes", "--hide", "velocity", "--hide",
        "contacts", "--hide", "graph", "--hide", "labels", "--hide", "trails"]


def shoot(*extra):
    # A fixed seed: the random room is different every run otherwise.
    subprocess.run([app, "--scenario", scenario, "--seed", "303",
                    "--screenshot", image,
                    "--view", "0", "75", "9", *HIDE, *extra],
                   check=True, capture_output=True)
    with open(image, "rb") as file:
        assert file.readline() == b"P6\n"
        width, height = map(int, file.readline().split())
        file.readline()
        return width, height, file.read()


def count(picture, colour, x0=0, x1=None, y0=0, y1=None):
    width, height, data = picture
    x1, y1 = x1 or width, y1 or height
    wanted = bytes(colour)
    found = 0
    for y in range(y0, y1):
        row = data[y * width * 3:(y + 1) * width * 3]
        for x in range(x0, x1):
            found += row[x * 3:x * 3 + 3] == wanted
    return found


failures = []
start = shoot("--show", "occupancy")
later = shoot("--show", "occupancy", "--ticks", "360")
off = shoot("--ticks", "360")
print("floor: start occupied", count(start, OCCUPIED), "cleared",
      count(start, CLEARED), "| later occupied", count(later, OCCUPIED),
      "cleared", count(later, CLEARED), "| off occupied", count(off, OCCUPIED),
      "cleared", count(off, CLEARED))
if count(start, OCCUPIED) < 200:
    failures.append("no occupied cells drawn on the floor at the start")
if count(start, CLEARED) != 0:
    failures.append("cleared cells drawn before anything moved")
if count(later, CLEARED) < 100:
    failures.append("no cleared path drawn after the robot pushed rubble")
if count(off, OCCUPIED) + count(off, CLEARED) > 20:
    failures.append("the map is drawn with its overlay off")

# The panel sits at the left; its map pictures are under the contact list
# (x0, x1, y0, y1; above the coloured "Cleared" text, which is nearly the
# same green).
panel = shoot("--ticks", "360", "--panel", "--expand-panel")
left_half = (15, 183, 290, 470)  # "Start"
right_half = (183, 352, 290, 470)  # "Now"
start_green = count(panel, CLEARED, *left_half)
now_green = count(panel, CLEARED, *right_half)
start_orange = count(panel, OCCUPIED, *left_half)
print("panel: Start orange", start_orange, "green", start_green,
      "| Now green", now_green)
if start_orange < 200:
    failures.append("the panel's Start map shows no occupied cells")
if start_green != 0:
    failures.append("the panel's Start map shows cleared cells")
if now_green < 50:
    failures.append("the panel's Now map shows no cleared cells")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("floor map OK")
