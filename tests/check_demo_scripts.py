"""Check the demo scripts (P10.2).

Usage: check_demo_scripts.py <rubblesim executable> <repository> <folder>

Runs scripts/run_demo.sh and scripts/export_demo_frames.sh with the given
rubblesim (RUBBLESIM_BIN, so nothing is built), and checks:
  - --list names six demos, and every scenario file exists;
  - an unknown demo or a bad FRAMES is refused (exit 2) before anything runs;
  - run_demo.sh passes options through: a headless run gives the same state
    hash as calling rubblesim directly;
  - export_demo_frames.sh exports evenly spaced ticks from the first to the
    last, the export passes --check-export, and its replay.json is the
    recorded run (the same number of ticks);
  - two exports go into two numbered folders, and a short run doesn't ask
    for the same tick twice.
"""

import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

app = str(pathlib.Path(sys.argv[1]).resolve())
repo = pathlib.Path(sys.argv[2])
root = pathlib.Path(sys.argv[3]).resolve()
shutil.rmtree(root, ignore_errors=True)
root.mkdir(parents=True)
env = dict(os.environ, RUBBLESIM_BIN=app, TMPDIR=str(root))
failures = []


def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        failures.append(what)


def script(name, *args, **extra):
    return subprocess.run(["bash", str(repo / "scripts" / name), *args],
                          capture_output=True, text=True,
                          env=dict(env, **extra))


# --list: six demos, each a real file.
listing = script("run_demo.sh", "--list")
rows = [line.split() for line in listing.stdout.splitlines()]
check(listing.returncode == 0 and len(rows) == 6, "--list names six demos")
check(all((repo / path).is_file() for _, path in rows),
      "every demo's scenario file exists")

# Refusals, before anything runs.
for name, args, extra in [
        ("run_demo.sh", ["nope"], {}),
        ("export_demo_frames.sh", ["nope", str(root / "x")], {}),
        ("export_demo_frames.sh", ["jam", str(root / "x")], {"FRAMES": "0"})]:
    result = script(name, *args, **extra)
    check(result.returncode == 2 and result.stderr.strip() != "",
          f"{name} {' '.join(args)} {extra or ''} is refused with a reason")
check(not (root / "x").exists(), "a refused export writes nothing")

# Options pass through: the same run as rubblesim itself.
hash_line = re.compile(r"^state hash ([0-9a-f]{16})$", re.M)
demo = script("run_demo.sh", "doorway", "--headless", "--ticks", "240")
direct = subprocess.run([app, "--scenario",
                         str(repo / "configs/blocked_doorway.json"),
                         "--headless", "--ticks", "240"],
                        capture_output=True, text=True)
a, b = hash_line.search(demo.stdout), hash_line.search(direct.stdout)
check(demo.returncode == 0 and a and b and a.group(1) == b.group(1),
      "run_demo.sh doorway --headless matches rubblesim directly")

# Export: 3 frames of the stack collapse (a scripted 1200-tick run).
out = root / "out"
export = script("export_demo_frames.sh", "stack", str(out), FRAMES="3")
print(export.stdout, export.stderr)
check(export.returncode == 0, "export_demo_frames.sh stack succeeds")
folder = out / "scenario_0001"
ticks = sorted(int(p.stem.split("_")[1])
               for p in (folder / "frames/rgb").glob("frame_*.png"))
check(ticks == [0, 600, 1200], f"frames at 0, 600 and 1200 (got {ticks})")
checked = subprocess.run([app, "--check-export", str(folder)],
                         capture_output=True, text=True)
check(checked.returncode == 0 and "all valid" in checked.stdout,
      "the export passes --check-export")
replay = json.loads((folder / "replay.json").read_text())
check(replay.get("ticks") == 1200, "replay.json is the recorded run")
check(not list(root.glob("rubblesim_demo.*")),
      "the temporary recording is removed")

# A second export, short: 5 frames asked of 2 ticks gives 0, 1, 2 once each.
short = script("export_demo_frames.sh", "objects", str(out),
               FRAMES="5", TICKS="2")
second = out / "scenario_0002"
ticks = sorted(int(p.stem.split("_")[1])
               for p in (second / "frames/rgb").glob("frame_*.png"))
check(short.returncode == 0 and ticks == [0, 1, 2] and
      "Exporting 3 frames" in short.stdout,
      f"a second export, numbered 0002, without repeated ticks (got {ticks})")

if failures:
    print(f"{len(failures)} check(s) failed")
    sys.exit(1)
print("all demo script checks passed")
