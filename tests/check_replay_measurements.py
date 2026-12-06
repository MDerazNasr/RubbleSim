"""Check a replay jump restarts the measurements (P7.12, P7.15).

Usage: check_replay_measurements.py <rubblesim executable> <scenario> <dir>

Records the scenario's scripted run headless, then replays it headless and
jumps back to tick 0: the settling timer and the run metrics must start
again from there (nothing moved yet, nothing displaced), not carry on from
the end of the run. Jumping to the end of the recording, nothing has moved
since either.
"""

import pathlib
import subprocess
import sys

app, scenario, folder = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
folder.mkdir(parents=True, exist_ok=True)
recording = folder / "measure.json"


def run(*args):
    return subprocess.run([app, *args], check=True, capture_output=True,
                          text=True).stdout.splitlines()


full = run("--scenario", scenario, "--headless", "--record", str(recording))
failures = []
if not any(l.startswith("settling   moved at") for l in full):
    failures.append("the recorded run didn't move anything")
for tick, seconds in ((0, "0.00"), (1200, "10.00")):
    lines = run("--replay", str(recording), "--headless", "--seek", str(tick))
    settling = next(l for l in lines if l.startswith("settling"))
    moved = next(l for l in lines if l.startswith("metrics    moved"))
    print(f"seek {tick}: {settling} | {moved}")
    if settling != f"settling   nothing has moved yet ({seconds} s)":
        failures.append(f"after seeking to {tick}, settling carried on: "
                        f"{settling}")
    if not moved.startswith("metrics    moved 0.00 m in all"):
        failures.append(f"after seeking to {tick}, displacement carried on: "
                        f"{moved}")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("replay jumps restart the measurements")
