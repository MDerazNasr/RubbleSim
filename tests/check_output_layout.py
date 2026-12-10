"""Check an export run's folder (P9.9).

Usage: check_output_layout.py <rubblesim executable> <configs dir> <folder>

Exports the blocked doorway at ticks 0, 300 and 600 with --export-frame,
then checks, as an outside tool would:
  - the folder has the scope's layout, every file metadata.json's patterns
    name exists, and metadata.json lists the frames, replay and timings;
  - a second export goes into scenario_0002 and is identical (bar timings);
  - each frame matches the single-file options at the same tick: the same
    depth millimetres and ids (16-bit PNG here, PGM there), byte-identical
    poses, contacts, occupancy and heatmap;
  - benchmark.csv has one row per tick, with export time only on the
    exported ticks;
  - replaying the export's replay.json and exporting again gives the same
    poses, contacts, maps, depth and ids (Phase 9's done-when).
"""

import csv
import json
import pathlib
import re
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from png_reader import read_png16  # noqa: E402

app, configs, root = sys.argv[1], pathlib.Path(sys.argv[2]), \
    pathlib.Path(sys.argv[3])
shutil.rmtree(root, ignore_errors=True)
scenario = str(configs / "blocked_doorway.json")
frames = [0, 300, 600]
failures = []


def export(*source, out):
    flags = [a for f in frames for a in ("--export-frame", str(f))]
    result = subprocess.run([app, *source, *flags, "--output", str(out)],
                            check=True, capture_output=True, text=True)
    return pathlib.Path(re.search(r"^exported\s+(\S+)$", result.stdout,
                                  re.M).group(1))


first = export("--scenario", scenario, out=root / "out")
second = export("--scenario", scenario, out=root / "out")
if first.name != "scenario_0001" or second.name != "scenario_0002":
    failures.append(f"folders {first.name}, {second.name}: expected "
                    "scenario_0001 then scenario_0002")

# The layout, through the metadata as a tool would read it.
meta = json.loads((first / "metadata.json").read_text())
if meta["exported_frames"] != frames or meta["frame_count"] != 600:
    failures.append(f"metadata frames {meta['exported_frames']}, count "
                    f"{meta['frame_count']}")
listed = {o["kind"]: o for o in meta["exported_outputs"]}
kinds = ["rgb", "depth", "object_id", "occupancy", "contact_heatmap",
         "poses", "contacts"]
for kind in ["replay", "benchmark"] + kinds:
    if kind not in listed:
        failures.append(f"metadata doesn't list {kind}")
for kind in ("replay", "benchmark"):
    if not (first / listed[kind]["path"]).exists():
        failures.append(f"{listed[kind]['path']} is missing")
files = []  # every per-frame file, relative to the folder
for kind in kinds:
    pattern = listed[kind]["path"]
    if not pattern.startswith(f"frames/{kind}/frame_"):
        failures.append(f"{kind}'s pattern {pattern} isn't the scope's")
    for f in frames:
        name = pattern.format(frame=f)
        files.append(name)
        if not (first / name).exists():
            failures.append(f"{name} is missing")
expected = {"frames/rgb/frame_0300.png", "frames/depth/frame_0600.png",
            "frames/contacts/frame_0000.json"}
if not expected <= set(files):
    failures.append("patterns don't give frame_NNNN names")

# Nothing else in frames/ (previews are for people, not the layout).
found = {str(p.relative_to(first)) for p in (first / "frames").rglob("*")
         if p.is_file()}
if found - set(files):
    failures.append(f"unlisted files: {sorted(found - set(files))[:3]}")
if failures:  # the comparisons below need the files
    print("\n".join(failures))
    sys.exit(1)

camera = meta["camera_params"]
w, h, _ = read_png16(first / "frames/depth/frame_0300.png")
if (w, h) != (camera["width"], camera["height"]):
    failures.append(f"depth is {w} x {h}, not the camera's size")

# Exporting twice: the same files, byte for byte (timings aside).
for name in files + ["metadata.json", "replay.json"]:
    if (first / name).read_bytes() != (second / name).read_bytes():
        failures.append(f"{name} differs between two exports")

# The same frame through the single-file options.
single = root / "single"
single.mkdir(parents=True)
subprocess.run([app, "--scenario", scenario, "--screenshot",
                str(single / "w.ppm"), "--ticks", "300", "--sensor",
                str(single / "rgb.png"), "--depth", str(single / "d.pgm"),
                "--ids", str(single / "i.pgm"), "--occupancy",
                str(single / "o.png"), "--heatmap", str(single / "h.png"),
                "--poses", str(single / "p.json"), "--contacts",
                str(single / "c.json")], check=True, capture_output=True)


def pgm16(path):
    data = path.read_bytes()
    head = re.match(rb"P5\n(\d+) (\d+)\n65535\n", data)
    width, height = int(head.group(1)), int(head.group(2))
    body = data[head.end():]
    return [[body[2 * (y * width + x)] << 8 | body[2 * (y * width + x) + 1]
             for x in range(width)] for y in range(height)]


for name, other in (("depth", "d.pgm"), ("object_id", "i.pgm")):
    if read_png16(first / f"frames/{name}/frame_0300.png")[2] != \
            pgm16(single / other):
        failures.append(f"{name} at 300 differs from the single-file PGM")
for name, other in (("rgb", "rgb.png"), ("occupancy", "o.png"),
                    ("contact_heatmap", "h.png"), ("poses", "p.json"),
                    ("contacts", "c.json")):
    ext = "json" if name in ("poses", "contacts") else "png"
    if (first / f"frames/{name}/frame_0300.{ext}").read_bytes() != \
            (single / other).read_bytes():
        failures.append(f"{name} at 300 differs from the single-file export")

# Timings: a row per tick; export time on exported ticks only.
rows = list(csv.DictReader((first / "benchmark.csv").open()))
ticks = [int(r["tick"]) for r in rows]
if ticks != list(range(1, 601)):
    failures.append(f"benchmark.csv ticks {ticks[:3]}...{ticks[-3:]}, "
                    "expected 1 to 600")
timed = [int(r["tick"]) for r in rows if float(r["export_ms"]) > 0]
if timed != [300, 600]:
    failures.append(f"export time on ticks {timed}, expected [300, 600]")
if any(r["mode"] != "export" for r in rows):
    failures.append("benchmark.csv rows don't say mode export")

# Replaying the export's recording gives the same frames.
replayed = export("--replay", str(first / "replay.json"), out=root / "replay")
for name in files + ["replay.json"]:
    if (first / name).read_bytes() != (replayed / name).read_bytes():
        failures.append(f"{name} differs when exported from the replay")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print(f"layout ok: {len(files)} frame files in {first.name}, identical in "
      f"{second.name} and from the replay; frame 300 matches the "
      "single-file exports; 600 timing rows")
