"""Record headless runs and check the files (P6.3).

Usage: check_record.py <rubblesim executable> <configs folder> <output folder>

- The same run recorded twice gives byte-identical files.
- The file is a version-3 RubbleSim recording holding the scenario, the seed
  used, the engine, every object's start and exactly one command per tick, and
  a state hash every 60 ticks.
- --seed is recorded instead of the file's seed; the demo scene records no
  scenario.
"""

import json
import pathlib
import subprocess
import sys

app = sys.argv[1]
configs = pathlib.Path(sys.argv[2])
out = pathlib.Path(sys.argv[3])
out.mkdir(parents=True, exist_ok=True)


def record(name, *args, ticks=600):
    path = out / name
    result = subprocess.run([app, *args, "--record", str(path)],
                            capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    assert f"Recorded {ticks} ticks to {path}" in result.stdout, result.stdout
    return path


doorway = ["--scenario", str(configs / "blocked_doorway.json"), "--headless",
           "--ticks", "600"]
first = record("first.json", *doorway)
second = record("second.json", *doorway)
assert first.read_bytes() == second.read_bytes(), "same run, different files"

data = json.loads(first.read_text())
assert data["format"] == "rubblesim-recording" and data["version"] == 3
assert data["scenario"]["name"] == "Blocked doorway", data["scenario"]
assert len(data["scenario"]["objects"]) > 0, "scenario not kept whole"
assert data["seed"] == 42 and data["physics"] == "box"
assert abs(data["timestep"] - 1 / 120) < 1e-9, data["timestep"]
assert data["ticks"] == 600
assert sum(run[2] for run in data["commands"]) == 600
assert all(run[2] >= 1 for run in data["commands"])
# Consecutive runs differ (else they would have been merged).
assert all(a[:2] != b[:2] for a, b in zip(data["commands"], data["commands"][1:]))
assert len(data["initial"]["objects"]) == 30
assert len(data["initial"]["hash"]) == 16
# A checkpoint every 60 ticks, the last at the final tick.
assert data["check_every"] == 60
assert [c[0] for c in data["checks"]] == list(range(60, 601, 60)), data["checks"]
assert all(len(c[1]) == 16 for c in data["checks"])

seeded = json.loads(record("seed7.json", *doorway, "--seed", "7").read_text())
assert seeded["seed"] == 7 and seeded["scenario"]["seed"] == 42
assert seeded["initial"]["hash"] != data["initial"]["hash"]

# 650 ticks: not a multiple of 60, so the last checkpoint is the run's end.
demo = json.loads(record("demo.json", "--headless", "--ticks", "650",
                         ticks=650).read_text())
assert demo["scenario"] is None and demo["ticks"] == 650
assert [c[0] for c in demo["checks"]][-2:] == [600, 650], demo["checks"]

# "seed": "fresh" (P7.5): two runs pick different seeds, and say so.
seeds = set()
for _ in range(2):
    result = subprocess.run([app, "--scenario", str(configs / "random_room.json"),
                             "--headless", "--ticks", "1"],
                            capture_output=True, text=True, check=True)
    line = [l for l in result.stdout.splitlines() if l.startswith("Seed ")]
    assert line and "repeat this run with --seed" in line[0], result.stdout
    seeds.add(line[0].split()[1])
assert len(seeds) == 2, f"two fresh runs used the same seed {seeds}"

print(f"recordings ok: {len(data['commands'])} command runs for 600 ticks, "
      f"{first.stat().st_size} bytes")
