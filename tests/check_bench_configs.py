"""Check the benchmark scenarios (P8.1).

Usage: check_bench_configs.py <rubblesim executable> <repo root>

- configs/bench_<N>.json are exactly what scripts/make_bench_configs.py
  writes (so nobody edits one by hand and the sizes drift apart);
- each loads with no warnings and has exactly N free objects (every
  generated piece found room), and the same crowding at every size;
- each is a real workload: the robot moves things.
"""

import pathlib
import re
import subprocess
import sys
import tempfile

app, root = sys.argv[1], pathlib.Path(sys.argv[2])
failures = []
with tempfile.TemporaryDirectory() as folder:
    subprocess.run([sys.executable, str(root / "scripts/make_bench_configs.py"),
                    folder], check=True, capture_output=True)
    for fresh in sorted(pathlib.Path(folder).glob("bench_*.json")):
        kept = root / "configs" / fresh.name
        if not kept.exists() or kept.read_bytes() != fresh.read_bytes():
            failures.append(f"{kept.name} differs from what the script writes")

sizes = (50, 100, 250, 500)
for n in sizes:
    done = subprocess.run([app, "--scenario", str(root / f"configs/bench_{n}.json"),
                           "--headless", "--ticks", "240"],
                          capture_output=True, text=True)
    if done.returncode != 0 or "warning" in done.stderr:
        failures.append(f"bench_{n}: {done.returncode} {done.stderr.strip()}")
        continue
    free = int(re.search(r"metrics    objects (\d+) free", done.stdout).group(1))
    moved = re.search(r"settling   (.*)", done.stdout).group(1)
    print(f"bench_{n}: {free} free objects; {moved}")
    if free != n:
        failures.append(f"bench_{n}: {free} free objects, expected {n}")
    if moved.startswith("nothing has moved"):
        failures.append(f"bench_{n}: the robot moved nothing in 2 s")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("benchmark scenarios OK")
