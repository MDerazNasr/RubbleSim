"""Check the benchmark mode (P8.2).

Usage: check_benchmark.py <rubblesim executable> <scenario>

- headless (simulation only) and drawn (offscreen) both report the ticks
  measured and the warm-up dropped, as asked;
- a drawn frame includes the simulation, so it takes at least as long;
- both run the real simulation: their final state hash equals a plain
  headless run of the same number of ticks (warm-up + measured);
- nothing interactive is printed (no "Scripted run" prompt).
"""

import re
import subprocess
import sys

app, scenario = sys.argv[1:]
WARMUP, TICKS = 60, 240


def run(*args):
    done = subprocess.run([app, "--scenario", scenario, *args],
                          capture_output=True, text=True, check=True)
    return done.stdout


def value(text, pattern):
    return float(re.search(pattern, text).group(1))


failures = []
plain = run("--headless", "--ticks", str(WARMUP + TICKS))
expected = re.search(r"state hash (\w+)", plain).group(1)
for mode in (["--headless"], []):
    out = run("--benchmark", *mode, "--warmup", str(WARMUP), "--ticks",
              str(TICKS))
    name = "headless" if mode else "drawn"
    frame = value(out, r"frame +([0-9.]+) ms")
    simulation = value(out, r"simulation ([0-9.]+) ms")
    print(f"{name}: frame {frame} ms, simulation {simulation} ms")
    if f"ticks      {TICKS} measured after {WARMUP} warm-up ticks" not in out:
        failures.append(f"{name}: wrong tick counts:\n{out}")
    if re.search(r"state hash (\w+)", out).group(1) != expected:
        failures.append(f"{name}: the benchmark's world differs from a "
                        "plain run's")
    if "Scripted run" in out:
        failures.append(f"{name}: printed the interactive prompt")
    if simulation <= 0.0 or frame < simulation:
        failures.append(f"{name}: frame {frame} ms < simulation "
                        f"{simulation} ms")
    if not mode:
        if "drawn offscreen at 1280 x 720" not in out:
            failures.append("drawn: doesn't say it drew")
        if frame <= simulation:
            failures.append("drawn: drawing took no time")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("benchmark mode OK")
