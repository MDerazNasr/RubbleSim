"""Record runs, play them back, and check the playback is the same run (P6.4).

Usage: check_replay.py <rubblesim executable> <configs folder> <output folder>

- A headless replay ends on exactly the state hash the recorded run ended on
  (the box doorway and the MuJoCo shapes scene, and with --seed).
- Recording a replay gives back the same file, byte for byte, including a
  hand-made recording where the robot stands still for a while.
- A recording whose scene no longer builds the same is warned about, naming
  the object.
- Checkpoints: a replay that drifts says on which tick and exits with 1; a
  version 1 file (no checkpoints) still plays.
- --seek lands where playing straight would; the timeline slider shows the
  tick.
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
         # A fresh seed each run (P7.5): the recording keeps the seed and the
         # catalogue, so the replay draws the same random objects.
         ("random", ["--scenario", str(configs / "random_room.json")]),
         ("demo", [])]
for name, scene in cases:
    recorded = out / f"{name}.json"
    original = run(*scene, "--headless", "--ticks", "600",
                   "--record", str(recorded))
    replayed = run("--replay", str(recorded), "--headless")
    assert "Replaying 600 ticks" in replayed.stdout, replayed.stdout
    assert "verified   10 of 10 checkpoints match" in replayed.stdout, \
        replayed.stdout
    # Keyframes at ticks 0, 120, ..., 600 (P6.6).
    assert "keyframes  6 (every 120 ticks)" in replayed.stdout, replayed.stdout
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
data["checks"] = []  # the recorded run's checkpoints don't apply any more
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

# A replay that stops matching (P6.5): change the checkpoint at tick 300 as
# if the run had gone differently there. Playback says where, and fails.
data = json.loads((out / "doorway.json").read_text())
data["checks"][4][1] = "0123456789abcdef"
assert data["checks"][4][0] == 300
tampered = out / "tampered.json"
tampered.write_text(json.dumps(data))
result = subprocess.run([app, "--replay", str(tampered), "--headless"],
                        capture_output=True, text=True)
assert result.returncode == 1, result.stdout
assert "no longer matches the recording at tick 300 (recorded " \
    "0123456789abcdef" in result.stderr, result.stderr
assert "verified   NO: differs from the recording at tick 300" in \
    result.stdout, result.stdout
print("changed checkpoint: found at tick 300")

# A version 1 recording (before checkpoints) still plays.
data = json.loads((out / "doorway.json").read_text())
data["version"] = 1
del data["check_every"], data["checks"]
old = out / "version1.json"
old.write_text(json.dumps(data))
result = run("--replay", str(old), "--headless")
assert "checking 0 checkpoints" in result.stdout, result.stdout
assert "verified   0 of 0 checkpoints match" in result.stdout

# Jumping (P6.8, --seek): forwards from the start, backwards from the end,
# and past the end, each landing on the straight run's state.
def hash_of(*args):
    return final_hash(run("--replay", str(out / "doorway.json"), "--headless",
                          *args))


assert hash_of("--seek", "130") == hash_of("--ticks", "130")
assert hash_of("--ticks", "100", "--seek", "590") == hash_of("--ticks", "590")
result = run("--replay", str(out / "doorway.json"), "--headless", "--seek",
             "130")
assert "seek       to tick 130 from keyframe 120 (10 ticks simulated)" in \
    result.stdout, result.stdout
assert hash_of("--ticks", "300", "--seek", "9999") == hash_of()  # the end
print("seek: lands on the straight run's states")

# Many jumps in a row through the app (P6.9): a fixed random walk; the state
# after the last equals playing straight to that tick.
import random
walk = random.Random(9).sample(range(601), 20)
result = run("--replay", str(out / "doorway.json"), "--headless",
             *[arg for tick in walk for arg in ("--seek", str(tick))])
assert result.stdout.count("seek       to tick") == 20, result.stdout
assert final_hash(result) == hash_of("--ticks", str(walk[-1])), walk
print(f"20 jumps: ends exactly as playing to tick {walk[-1]}")

# The timeline slider shows where the replay is: its handle a quarter of the
# way along at tick 150 of 600.
image = out / "timeline.ppm"
run("--replay", str(out / "doorway.json"), "--panel", "--expand-panel", "--screenshot",
    str(image), "--ticks", "600", "--seek", "150")
with open(image, "rb") as file:
    assert file.readline() == b"P6\n"
    width, height = map(int, file.readline().split())
    file.readline()
    pixels = file.read()


def pixel(x, y):
    i = (y * width + x) * 3
    return tuple(pixels[i:i + 3])


FRAME, GRAB = (30, 48, 74), (61, 133, 224)
slider = None
for y in range(height // 2):
    row = [pixel(x, y) for x in range(0, 420)]
    if row.count(FRAME) > 250 and GRAB in row:
        slider = (y, row)
        break
assert slider, "no timeline slider in the panel"
y, row = slider
left = row.index(FRAME)
right = len(row) - 1 - row[::-1].index(FRAME)
grab = [x for x, c in enumerate(row) if c == GRAB]
centre = (grab[0] + grab[-1]) / 2
# ImGui keeps the 12-pixel handle 2 pixels inside the frame.
fraction = (centre - (left + 2 + 6)) / ((right - left + 1) - 4 - 12)
assert abs(fraction - 0.25) < 0.02, f"handle at {fraction:.3f}, expected 0.25"
print(f"timeline: handle at {fraction:.3f} of the way for tick 150 of 600")

# Screenshots of a replay.
image = out / "replay.ppm"
run("--replay", str(out / "doorway.json"), "--screenshot", str(image),
    "--ticks", "120")
assert image.stat().st_size > 1000
print("replays ok")
