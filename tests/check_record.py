"""Record headless runs and check the files (P6.3).

Usage: check_record.py <rubblesim executable> <configs folder> <output folder>

- The same run recorded twice gives byte-identical files.
- The file is a version-1 RubbleSim recording holding the scenario, the seed
  used, the engine, every object's start and exactly one command per tick.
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


def record(name, *args):
    path = out / name
    result = subprocess.run([app, *args, "--record", str(path)],
                            capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    assert f"Recorded 600 ticks to {path}" in result.stdout, result.stdout
    return path


doorway = ["--scenario", str(configs / "blocked_doorway.json"), "--headless",
           "--ticks", "600"]
first = record("first.json", *doorway)
second = record("second.json", *doorway)
assert first.read_bytes() == second.read_bytes(), "same run, different files"

data = json.loads(first.read_text())
assert data["format"] == "rubblesim-recording" and data["version"] == 1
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

seeded = json.loads(record("seed7.json", *doorway, "--seed", "7").read_text())
assert seeded["seed"] == 7 and seeded["scenario"]["seed"] == 42
assert seeded["initial"]["hash"] != data["initial"]["hash"]

demo = json.loads(record("demo.json", "--headless", "--ticks", "600")
                  .read_text())
assert demo["scenario"] is None and demo["ticks"] == 600

print(f"recordings ok: {len(data['commands'])} command runs for 600 ticks, "
      f"{first.stat().st_size} bytes")
