"""Check every example scenario runs deterministically (P6.2).

Usage: check_determinism.py <rubblesim executable> <configs folder> [ticks]

Two checks per scenario:

1. In one process: --check-determinism builds the scene twice and steps both
   side by side, comparing state hashes every tick.
2. Across processes: two separate --headless runs must print the same final
   state hash. Separate processes get different memory addresses (address
   space layout randomisation) and a fresh allocator, so a result that
   depends on where something sits in memory (sorting by pointer, iterating
   an unordered container of pointers, an uninitialised value) can agree
   within one process but not between two.
"""

import pathlib
import subprocess
import sys

app = sys.argv[1]
# Every scenario: all the .json files except the object catalogue (P7.4).
configs = sorted(path for path in pathlib.Path(sys.argv[2]).glob("*.json")
                 if path.name != "objects.json")
ticks = sys.argv[3] if len(sys.argv) > 3 else "600"
assert configs, "no scenarios found"


def run(*args):
    result = subprocess.run([app, *args], capture_output=True, text=True)
    return result.returncode, result.stdout


failures = []
for config in configs:
    # A fixed seed: scenarios with "seed": "fresh" (P7.5) would otherwise
    # pick a different one in each process.
    code, out = run("--scenario", str(config), "--seed", "4242",
                    "--check-determinism", "--ticks", ticks)
    if code != 0:
        failures.append(f"{config.name}: in one process\n{out}")
        continue
    hashes = set()
    for _ in range(2):
        code, out = run("--scenario", str(config), "--seed", "4242",
                        "--headless", "--ticks", ticks)
        assert code == 0, out
        hashes.update(line.split()[-1] for line in out.splitlines()
                      if line.startswith("state hash"))
    if len(hashes) != 1:
        failures.append(f"{config.name}: across processes {sorted(hashes)}")
        continue
    print(f"{config.name}: identical over {ticks} ticks, {hashes.pop()}")

assert not failures, "\n".join(failures)
print(f"all {len(configs)} scenarios deterministic")
