"""Check metadata.json against the exports it describes (P9.8).

Usage: check_metadata.py <rubblesim executable> <configs dir> <folder>

Exports everything for the blocked doorway at tick 600, then reads the
metadata like an outside tool would: every listed file exists with the
size the metadata says (images: the camera's width and height; maps: the
floor grid's), and the camera parameters are right: projecting each
moving object's position (from poses.json) with the metadata's camera
pose and intrinsics lands on that object in the object-ID mask, for nearly
all objects (a few may be hidden behind others).
"""

import json
import math
import pathlib
import re
import struct
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from png_reader import read_png  # noqa: E402

app, configs, folder = sys.argv[1], pathlib.Path(sys.argv[2]), \
    pathlib.Path(sys.argv[3])
folder.mkdir(parents=True, exist_ok=True)
files = {"--sensor": "rgb.png", "--depth": "depth.pgm", "--ids": "ids.pgm",
         "--occupancy": "occupancy.png", "--heatmap": "heatmap.png",
         "--poses": "poses.json", "--contacts": "contacts.json",
         "--metadata": "metadata.json"}
args = [a for flag, name in files.items() for a in (flag, str(folder / name))]
subprocess.run([app, "--scenario", str(configs / "blocked_doorway.json"),
                "--screenshot", str(folder / "window.ppm"), "--ticks", "600",
                *args], check=True, capture_output=True)
meta = json.loads((folder / "metadata.json").read_text())
failures = []
camera = meta["camera_params"]
grid = meta["conventions"]["floor_grid"]


def pgm_size(path):
    header = re.match(rb"P5\n(\d+) (\d+)\n", path.read_bytes())
    return int(header.group(1)), int(header.group(2))


listed = {o["kind"]: pathlib.Path(o["path"]) for o in meta["exported_outputs"]}
for kind in ("rgb", "depth", "depth_preview", "object_id",
             "object_id_preview", "occupancy", "contact_heatmap", "poses",
             "contacts"):
    if kind not in listed or not listed[kind].exists():
        failures.append(f"{kind} isn't listed, or its file is missing")
camera_size = (camera["width"], camera["height"])
grid_size = (grid["width"], grid["depth"])
for kind, expected in (("rgb", camera_size), ("depth_preview", camera_size),
                       ("occupancy", grid_size),
                       ("contact_heatmap", grid_size)):
    size = read_png(listed[kind])[:2]
    if size != expected:
        failures.append(f"{kind} is {size}, metadata says {expected}")
for kind in ("depth", "object_id"):
    if pgm_size(listed[kind]) != camera_size:
        failures.append(f"{kind} isn't the camera's size")

# Project with the metadata's camera, look up the ID mask.
eye, target = camera["position"], camera["look_at"]


def sub(a, b): return [x - y for x, y in zip(a, b)]
def dot(a, b): return sum(x * y for x, y in zip(a, b))


def unit(a):
    length = math.sqrt(dot(a, a))
    return [x / length for x in a]


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0]]


forward = unit(sub(target, eye))
right = unit(cross(forward, camera["up"]))
up = cross(right, forward)
k = camera["intrinsics"]
raw = listed["object_id"].read_bytes()
start = re.match(rb"P5\n\d+ \d+\n65535\n", raw).end()
width, height = camera_size
ids = struct.unpack(f">{width * height}H", raw[start:])
poses = json.loads(listed["poses"].read_text())
hits = total = 0
for o in poses["objects"]:
    if o["is_static"]:
        continue
    d = sub(o["position"], eye)
    z = dot(d, forward)
    u = k["cx"] + k["fx"] * dot(d, right) / z
    v = k["cy"] - k["fy"] * dot(d, up) / z
    if not (0 <= u < width and 0 <= v < height):
        continue
    total += 1
    hits += ids[int(v) * width + int(u)] == o["object_id"] + 1
print(f"{hits} of {total} objects found where the metadata's camera puts "
      "them")
if total < 10 or hits < 0.8 * total:
    failures.append("the camera parameters don't match the images")
if meta["frame_count"] != 600 or meta["scenario_name"] != "Blocked doorway":
    failures.append("wrong frame count or scenario name")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("metadata OK")
