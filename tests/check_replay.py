"""Record runs, play them back, and check the playback is the same run (P6.4).

Usage: check_replay.py <rubblesim executable> <configs folder> <output folder>

- A headless replay ends on exactly the state hash the recorded run ended on
  (the box doorway and the MuJoCo shapes scene, and with --seed).
- Recording a replay gives back the same file, byte for byte, including a
  hand-made recording where the robot stands still for a while.
- A recording whose scene no longer builds the same is warned about, naming
  the object.
- --replay works for screenshots too (that's how the demo GIF is made).
"""

import json
import pathlib
import subprocess
import sys

app = sys.argv[1]
configs = pathlib.Path(sys.argv[2])
out = pathlib.Path(sys.argv[3])
out.mkdir(parents=True, exist_ok=True)


def run(*args):
    result = subprocess.run([app, *args], capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    return result


def final_hash(result):
    return [line.split()[-1] for line in result.stdout.splitlines()
            if line.startswith("state hash")][0]


cases = [("doorway", ["--scenario", str(configs / "blocked_doorway.json")]),
         ("doorway7", ["--scenario", str(configs / "blocked_doorway.json"),
                       "--seed", "7"]),
         ("shapes", ["--scenario", str(configs / "shapes_test.json")]),
         ("demo", [])]
for name, scene in cases:
    recorded = out / f"{name}.json"
    original = run(*scene, "--headless", "--ticks", "600",
                   "--record", str(recorded))
    replayed = run("--replay", str(recorded), "--headless")
    assert "Replaying 600 ticks" in replayed.stdout, replayed.stdout
    assert "warning" not in replayed.stderr, replayed.stderr
    assert final_hash(replayed) == final_hash(original), \
        f"{name}: replay ends on {final_hash(replayed)}, " \
        f"recorded run on {final_hash(original)}"
    again = out / f"{name}-again.json"
    run("--replay", str(recorded), "--headless", "--record", str(again))
    assert again.read_bytes() == recorded.read_bytes(), \
        f"{name}: re-recording the replay changed the file"
    print(f"{name}: replay matches ({final_hash(original)})")

# Standing still: a hand-made recording with idle ticks in the middle.
data = json.loads((out / "doorway.json").read_text())
data["commands"] = [[0.0, -1.0, 100], [0.0, 0.0, 50], [1.0, 0.0, 100]]
data["ticks"] = 250
idle = out / "idle.json"
idle.write_text(json.dumps(data))
idle_again = out / "idle-again.json"
result = run("--replay", str(idle), "--headless", "--record", str(idle_again))
assert "Recorded 250 ticks" in result.stdout, result.stdout
assert json.loads(idle_again.read_text())["commands"] == data["commands"], \
    "standing-still ticks were not recorded"
print("standing still: recorded and replayed")

# A scene that no longer builds as recorded.
data = json.loads((out / "doorway.json").read_text())
data["initial"]["objects"][12]["position"][0] += 0.5
data["initial"]["hash"] = "0000000000000000"
moved = out / "moved.json"
moved.write_text(json.dumps(data))
result = run("--replay", str(moved), "--headless", "--ticks", "1")
assert "the scene builds differently now (object 12 starts at" in \
    result.stderr, result.stderr
print("changed scene: warned")

# Screenshots of a replay.
image = out / "replay.ppm"
run("--replay", str(out / "doorway.json"), "--screenshot", str(image),
    "--ticks", "120")
assert image.stat().st_size > 1000
print("replays ok")
