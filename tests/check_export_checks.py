"""Check the export checker and the export's own measurements (P9.11).

Usage: check_export_checks.py <rubblesim executable> <configs dir> <folder>

Exports the blocked doorway at ticks 0 and 300 (the export checks itself
when it finishes), then:
  - export_stats.csv has a row per file and kind, with the real file sizes
    and times above zero;
  - --check-export passes the untouched folder;
  - each kind of damage, made to a copy, is found and named: a missing
    file, an empty file, an object the mask shows but the poses don't
    list, a contact normal that isn't unit length, a poses file whose
    frame_id isn't its frame's number, a metadata field
    removed, and an 8-bit picture where a 16-bit one belongs.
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
failures = []

result = subprocess.run([app, "--scenario",
                         str(configs / "blocked_doorway.json"),
                         "--export-frame", "0", "--export-frame", "300",
                         "--output", str(root / "out")],
                        capture_output=True, text=True)
if result.returncode != 0 or "all valid" not in result.stdout:
    print(result.stdout, result.stderr)
    sys.exit(1)
good = root / "out" / "scenario_0001"

# Each file's time and size.
rows = list(csv.DictReader((good / "export_stats.csv").open()))
kinds = ["sensor_render", "rgb", "depth", "object_id", "occupancy",
         "contact_heatmap", "poses", "contacts"]
if [(int(r["frame"]), r["kind"]) for r in rows] != \
        [(f, k) for f in (0, 300) for k in kinds]:
    failures.append("export_stats.csv doesn't have one row per frame and "
                    "kind, in order")
for r in rows:
    if float(r["ms"]) <= 0:
        failures.append(f"{r['kind']} at {r['frame']} took no time")
    if r["kind"] == "sensor_render":
        continue
    folder, ext = r["kind"], "json" if r["kind"] in ("poses", "contacts") \
        else "png"
    size = (good / "frames" / folder /
            f"frame_{int(r['frame']):04d}.{ext}").stat().st_size
    if int(r["bytes"]) != size:
        failures.append(f"{r['kind']} at {r['frame']}: {r['bytes']} bytes "
                        f"recorded, the file has {size}")


def check(folder):
    run = subprocess.run([app, "--check-export", str(folder)],
                         capture_output=True, text=True)
    return run.returncode, run.stdout


code, out = check(good)
if code != 0 or "2 frames, 14 files" not in out:
    failures.append(f"the untouched export didn't pass: {out}")


def damaged(name, change, expected):
    copy = root / name
    shutil.copytree(good, copy)
    change(copy)
    code, out = check(copy)
    if code == 0 or not re.search(expected, out):
        failures.append(f"{name}: expected a problem matching "
                        f"'{expected}', got: {out.strip()}")


def edit_json(path, change):
    data = json.loads(path.read_text())
    change(data)
    path.write_text(json.dumps(data))


damaged("missing", lambda d: (d / "frames/poses/frame_0300.json").unlink(),
        r"frames/poses/frame_0300.json is missing")
damaged("empty", lambda d: (d / "frames/rgb/frame_0000.png").write_bytes(b""),
        r"frames/rgb/frame_0000.png is empty")


def drop_seen_object(d):
    # An object the mask shows (not the robot, so only the mask complains).
    _, _, rows = read_png16(d / "frames/object_id/frame_0300.png")
    poses = json.loads((d / "frames/poses/frame_0300.json").read_text())
    robot = poses["robot_object_id"]
    seen = sorted({v - 1 for row in rows for v in row if v} - {robot})
    victim = seen[len(seen) // 2]
    poses["objects"] = [o for o in poses["objects"]
                        if o["object_id"] != victim]
    (d / "frames/poses/frame_0300.json").write_text(json.dumps(poses))


damaged("unlisted", drop_seen_object,
        r"mask value \d+ is object \d+, which the poses don't list")
damaged("normal", lambda d: edit_json(
    d / "frames/contacts/frame_0300.json",
    lambda c: c["contact_pairs"][0].update(contact_normal=[0, 0, 0])),
    r"contact_normal isn't unit length")
damaged("frame_id", lambda d: edit_json(
    d / "frames/poses/frame_0300.json", lambda p: p.update(frame_id=299)),
    r"frames/poses/frame_0300.json: frame_id isn't 300")
damaged("metadata", lambda d: edit_json(
    d / "metadata.json", lambda m: m.pop("scenario_seed")),
    r"metadata.json has no \"scenario_seed\"")
damaged("eight_bit", lambda d: shutil.copy(
    d / "frames/occupancy/frame_0000.png", d / "frames/depth/frame_0000.png"),
    r"frame_0000.png isn't a 16-bit greyscale PNG")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print(f"export checks ok: {len(rows)} timed files; the untouched export "
      "passes; 7 kinds of damage found and named")
