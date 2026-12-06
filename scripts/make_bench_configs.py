#!/usr/bin/env python3
"""Write the benchmark scenarios (P8.1): configs/bench_<N>.json.

Each is the same kind of scene at a different size: N rubble objects,
placed from a fixed seed on a square floor that grows with N so the
crowding (objects per square metre) stays the same, and a robot that
drives straight through the middle so there is real contact work. Run it
again after changing the recipe; the files are deterministic.

Usage: scripts/make_bench_configs.py [output folder]
"""

import math
import pathlib
import sys

SIZES = (50, 100, 250, 500)
DENSITY = 1.5  # objects per square metre of the rubble field
# The mix, as shares of N: big pieces first so they find room.
MIX = (("crate", 0.10), ("plank", 0.05), ("pipe", 0.05), ("box", 0.30),
       ("rubble", 0.50))

HEADER = """// Benchmark scene (P8.1), {n} objects: written by
// scripts/make_bench_configs.py; edit the script, not this file.
// A {field:.1f} m square field of rubble ({density} objects per square
// metre) on a {arena} m floor; the robot drives through the middle for
// 8 s. The same recipe at every size, so timings compare fairly.
"""


def counts(n):
    """Whole counts per kind that add up to n exactly (largest remainder)."""
    raw = [(kind, n * share) for kind, share in MIX]
    whole = [(kind, math.floor(value)) for kind, value in raw]
    left = n - sum(c for _, c in whole)
    order = sorted(range(len(raw)), key=lambda i: raw[i][1] % 1, reverse=True)
    result = dict(whole)
    for i in order[:left]:
        result[raw[i][0]] += 1
    return [(kind, result[kind]) for kind, _ in MIX]


def scenario(n):
    field = math.sqrt(n / DENSITY)
    half = field / 2
    arena = math.ceil(field + 6)
    start = half + 1.5  # the robot starts in front of the field
    rules = ",\n".join(
        '    {{ "kind": "{k}", "count": {c}, "area": {{ "min": [{a:.2f}, {a:.2f}], '
        '"max": [{b:.2f}, {b:.2f}] }} }}'.format(k=kind, c=count, a=-half, b=half)
        for kind, count in counts(n) if count > 0)
    speed = min(1.0, (field + 3) / 8 / 2.0)  # cross the field in about 8 s
    return HEADER.format(n=n, field=field, density=DENSITY, arena=arena) + f"""{{
  "name": "Benchmark {n}",
  "seed": {1000 + n},
  "physics": "box",
  "cell_size": 1.0,
  "arena": {{ "width": {arena}, "depth": {arena}, "wall_height": 0.6, "wall_thickness": 0.2 }},

  "pusher": {{ "position": [0, {start:.2f}], "width": 1.4, "height": 0.5,
              "thickness": 0.15, "max_speed": 2.0 }},

  "generate": [
{rules}
  ],

  "drive": [
    {{ "at": 0.0, "move": [0, -{speed:.3f}] }},
    {{ "at": 8.0, "move": [0, 0] }}
  ],
  "run_seconds": 10,

  "cameras": [
    {{ "name": "overview", "target": [0, 0, 0], "yaw_degrees": 20,
      "pitch_degrees": 50, "distance": {max(6.0, field * 1.3):.1f} }}
  ]
}}
"""


def main():
    folder = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else
                          pathlib.Path(__file__).resolve().parent.parent /
                          "configs")
    for n in SIZES:
        path = folder / f"bench_{n}.json"
        path.write_text(scenario(n))
        print(path)


if __name__ == "__main__":
    main()
