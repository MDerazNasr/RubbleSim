"""Draw a screenshot with the control panel and check its timing section.

Usage: check_timing.py <rubblesim executable> <scenario.json> <output.ppm>

The numbers change from run to run, so this checks the layout: the frame-time
graph's box (a 60-pixel-tall blue field) with its line drawn in it, and the
table below it listing frame, simulation, broadphase, contacts and render,
then the candidate count: 7 lines of text with the table's header,
before the separator that ends the section.
"""

import subprocess
import sys

app, scenario, image = sys.argv[1:]
subprocess.run(
    [app, "--panel", "--expand-panel", "--scenario", scenario, "--ticks", "30",
     "--screenshot", image],
    check=True,
    stdout=subprocess.DEVNULL,
)

with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    assert file.readline() == b"255\n"
    data = file.read()


def pixel(x, y):
    start = (y * width + x) * 3
    return tuple(data[start : start + 3])


def is_blue(colour):
    r, g, b = colour
    return b > r + 30 and b > 60


def is_line(colour):
    r, g, b = colour
    return r > 90 and abs(r - g) < 6 and abs(g - b) < 6


# The graph's box: the tallest blue run down column x = 300, through the
# graph's line where it crosses (the section headers are blue too, but 20
# pixels tall).
best_top, best_length, top = 0, 0, None
for y in range(height + 1):
    blue = y < height and (is_blue(pixel(300, y)) or (
        top is not None and is_line(pixel(300, y))))
    if blue and top is None:
        top = y
    elif not blue and top is not None:
        if y - top > best_length:
            best_top, best_length = top, y - top
        top = None
assert 50 <= best_length <= 70, f"no graph box: tallest blue run {best_length}"
box_top, box_bottom = best_top, best_top + best_length

# The line: grey pixels (equal channels, bright) in the box's lower half; the
# steps take far less than the graph's 33 ms height, so it runs near the
# bottom, across most of the width.
line_columns = set()
for y in range((box_top + box_bottom) // 2, box_bottom):
    for x in range(20, 360):
        if is_line(pixel(x, y)):
            line_columns.add(x)
assert len(line_columns) > 200, f"graph line spans {len(line_columns)} px"

def is_separator(colour):
    r, g, b = colour  # ImGui's separator: a dim grey-blue line across
    return 50 < r < 90 and b - r >= 6


# The table: count lines of text below the box, up to the separator that
# ends the section.
lines, in_text = 0, False
y = box_bottom + 1
while y < height and not is_separator(pixel(300, y)):
    text = any(min(pixel(x, y)) > 200 for x in range(20, 120))
    if text and not in_text:
        lines += 1
    in_text = text
    y += 1
assert lines == 7, f"{lines} lines of text under the graph, expected 7"
print("timing ok")
