"""Check the technical documents (P10.5) against the repository.

Usage: check_docs.py <repository>

  - docs/architecture.md, collision_system.md, replay_system.md (P10.5),
    results.md and limitations.md (P10.6) and technical_report.md
    (P10.7) exist, and the README links to them;
  - every relative link in them points at a file that exists, and every
    #anchor at a heading that exists;
  - every module they name in backticks (`replay/StateHash`, `sim/`...)
    exists under include/rubblesim/ or src/;
  - the numbers they quote are the code's own: each pair below is a
    phrase in a document and the line in the code that sets it. Change a
    default and this fails until the document says the new value;
  - the technical report's measured numbers are the saved measurements'
    (benchmarks/results/*.csv), and its test counts are the repository's;
  - the README: links and pictures resolve, the scope's sections are there,
    it opens with a small GIF and the diagram, and every --option it shows
    exists in the program.
"""

import pathlib
import csv
import re
import statistics
import sys

repo = pathlib.Path(sys.argv[1])
docs = repo / "docs"
names = ["architecture.md", "collision_system.md", "replay_system.md",
         "results.md", "limitations.md", "technical_report.md"]
failures = []


def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        failures.append(what)


def anchor(heading):
    """GitHub's anchor for a heading: lower case, punctuation dropped,
    spaces to hyphens."""
    text = re.sub(r"[^\w\- ]", "", heading.strip().lower())
    return text.replace(" ", "-")


readme = (repo / "README.md").read_text()
# Exact names, compared as text: macOS's file system ignores case, so
# Path.exists() would accept `replay/KeyFrames` for replay/Keyframes.h.
headers = {p.relative_to(repo / "include/rubblesim").as_posix()
           for p in (repo / "include/rubblesim").rglob("*.h")}
sources = {p.relative_to(repo / "src").as_posix()
           for p in (repo / "src").rglob("*.cpp")}
for name in names:
    path = docs / name
    check(path.is_file(), f"docs/{name} exists")
    check(f"docs/{name}" in readme, f"the README links to docs/{name}")
    if not path.is_file():
        continue
    text = path.read_text()
    # Links: [text](target) outside code blocks.
    prose = re.sub(r"```.*?```", "", text, flags=re.S)
    for target in re.findall(r"\]\(([^)\s]+)\)", prose):
        if re.match(r"[a-z]+://", target):
            continue
        file_part, _, fragment = target.partition("#")
        linked = (path.parent / file_part) if file_part else path
        ok = linked.exists()
        if ok and fragment and linked.suffix == ".md":
            headings = re.findall(r"^#+ (.+)$", linked.read_text(), re.M)
            ok = fragment in {anchor(h) for h in headings}
        check(ok, f"{name}: link {target}")
    # Modules named like `replay/StateHash` or `sim/`.
    for module in sorted(set(re.findall(
            r"`((?:sim|physics|replay|rendering|profiling|export|app)"
            r"/[A-Za-z]*)`", text))):
        stem = module.rstrip("/")
        found = (f"{stem}.h" in headers or f"{stem}.cpp" in sources or
                 (module.endswith("/") and (repo / "src" / stem).is_dir()))
        check(found, f"{name}: module {module} exists")

# Numbers quoted in the documents, and where the code sets them.
quoted = [
    ("collision_system.md", "eight passes per step",
     "sim/Solver.h", r"int iterations = 8;"),
    ("collision_system.md", "above\n  1 m/s",
     "sim/Solver.h", r"float restitutionThreshold = 1\.0F;"),
    ("collision_system.md", "5 mm slop (40% a step)",
     "sim/Solver.h", r"float slop = 0\.005F;"),
    ("collision_system.md", "5 mm slop (40% a step)",
     "sim/Solver.h", r"float correctionRate = 0\.4F;"),
    ("collision_system.md", "its own friction (0.5)",
     "sim/Solver.h", r"float floorFriction = 0\.5F;"),
    ("collision_system.md", "slid off at 0.5 m/s",
     "sim/Solver.h", r"float tipSpeed = 0\.5F;"),
    ("collision_system.md", "under 5 cm/s for 0.5 s",
     "sim/Sleep.h", r"float speedLimit = 0\.05F;"),
    ("collision_system.md", "under 5 cm/s for 0.5 s",
     "sim/Sleep.h", r"float secondsToSleep = 0\.5F;"),
    ("collision_system.md", "more than 64 cells",
     "sim/SpatialHash.h", r"kMaxCellsPerObject = 64;"),
    ("collision_system.md", "mj_step x 4",
     "physics/MujocoModel.h", r"kMujocoSubsteps = 4;"),
    ("replay_system.md", "every 120 ticks",
     "replay/Keyframes.h", r"kDefaultInterval = 120;"),
    ("replay_system.md", "\"check_every\": 60",
     "replay/Recording.h", r"kDefaultCheckEvery = 60;"),
    ("replay_system.md", "(version 3)",
     "replay/Recording.h", r"kFormatVersion = 3;"),
    ("replay_system.md", "hash = 0xcbf29ce484222325",
     "replay/StateHash.h", r"kOffsetBasis = 0xcbf29ce484222325ULL;"),
    ("replay_system.md", "0x100000001b3",
     "replay/StateHash.h", r"kPrime = 0x00000100000001b3ULL;"),
]
for doc, phrase, header, pattern in quoted:
    text = (docs / doc).read_text() if (docs / doc).is_file() else ""
    code = (repo / "include/rubblesim" / header).read_text()
    check(phrase in text and re.search(pattern, code) is not None,
          f"{doc} says '{phrase.splitlines()[0]}', {header} agrees")

# The README (P10.8): every link and picture resolves, the scope's README
# requirements (section 18) each have their section, the GIF at the top
# exists and stays small, and every option it shows is one the program has.
readme_prose = re.sub(r"```.*?```", "", readme, flags=re.S)
readme_prose = re.sub(r"~~~.*?~~~", "", readme_prose, flags=re.S)
for target in re.findall(r"\]\(([^)\s]+)\)", readme_prose):
    if re.match(r"[a-z]+://", target):
        continue
    file_part, _, fragment = target.partition("#")
    file_part = file_part.replace("%20", " ")
    linked = (repo / file_part) if file_part else repo / "README.md"
    ok = linked.exists()
    if ok and fragment and linked.suffix == ".md":
        headings = re.findall(r"^#+ (.+)$", linked.read_text(), re.M)
        ok = fragment in {anchor(h) for h in headings}
    check(ok, f"README.md: link {target}")
readme_headings = re.findall(r"^#+ (.+)$", readme, re.M)
for section in ["Why robot–debris simulation?", "Features", "Architecture",
                "Simulation and collision", "Rendering and debug views",
                "Deterministic replay", "Benchmark mode",
                "Sensor and map export", "Results", "Build", "Run",
                "Demo scenarios", "Keys", "Benchmarks", "Limitations",
                "Future improvements"]:
    check(section in readme_headings, f"README.md has a '{section}' section")
first_picture = re.search(r"!\[[^\]]*\]\(((?![a-z]+://)[^)]+)\)", readme)
gif = repo / first_picture.group(1) if first_picture else None
check(gif is not None and gif.suffix == ".gif" and gif.exists()
      and readme.index(first_picture.group(0)) < readme.index("\n## "),
      "README.md opens with a demo GIF, before the first section")
check(gif is not None and gif.exists() and gif.stat().st_size < 2_000_000,
      "the README's GIF is under 2 MB")
check("```mermaid" in readme, "README.md has the architecture diagram")
help_text = (repo / "src/CommandLine.cpp").read_text()
# Options of other commands the README shows: run_demo.sh's --list,
# ctest's and doctest's.
others = {"--list", "--output-on-failure", "--test-dir", "--test-case"}
for option in sorted(set(re.findall(r"(?<![\w-])(--[a-z][a-z-]+)", readme))
                     - others):
    check(f'"{option}' in help_text, f"README.md's {option} is a real option")

# The technical report's measured numbers, worked out from the saved
# measurements the way results_tables.py does.
def rows(name):
    with open(repo / "benchmarks/results" / name, newline="") as file:
        return list(csv.DictReader(file))


# Read as it renders: the n:NAME number markers (P10.10) are invisible.
report = re.sub(r"<!-- /?n(?::\w+)? -->", "",
                (docs / "technical_report.md").read_text())
drawn = [r for r in rows("summary.csv")
         if r["mode"] == "drawn" and r["objects"] == "500"]


def median(column):
    return statistics.median(float(r[column]) for r in drawn)


scenarios = {r["scenario"]: r for r in rows("scenarios.csv")}


def cost_range(engine):
    costs = [float(r["tick_ms"]) * 1000 for r in scenarios.values()
             if r["engine"] == engine]
    return f"{min(costs):.0f}–{max(costs):.0f} µs"


doorway = scenarios["Blocked doorway"]
narrow = scenarios["Narrow path"]
jam = scenarios["Pipe and plank jam"]
stack = scenarios["Stack collapse"]
test_cases = sum(
    len(re.findall(r"^TEST_CASE\(", path.read_text(), re.M))
    for path in (repo / "tests").rglob("*.cpp"))
ctest_checks = len(re.findall(r"^\s*add_test\(",
                              (repo / "tests/CMakeLists.txt").read_text(),
                              re.M))
measured = [
    f"{median('fps'):,.0f} drawn frames a second",
    f"p95 frame time of\n  {median('p95_ms'):.3f} ms",
    f"takes {median('p50_ms'):.3f} ms at the median",
    f"and {median('p95_ms'):.3f} ms at p95",
    f"The simulation is {median('simulation_ms'):.3f} ms",
    f"clears {float(doorway['path_cleared_pct']):.0f}% of its blocked path "
    f"and settles {float(doorway['settle_after_s']):.2f} s",
    f"clears {float(narrow['path_cleared_pct']):.1f}%",
    f"clears {float(jam['path_cleared_pct']):.1f}%",
    f"settles {float(stack['settle_after_s']):.2f} s\n  after the hit",
    f"Our engine costs {cost_range('box')} a tick",
    f"MuJoCo\ncosts {cost_range('mujoco')}",
    f"{test_cases} unit and integration test cases, plus {ctest_checks} "
    f"checks",
]
for phrase in measured:
    check(phrase in report,
          f"technical_report.md says '{phrase.splitlines()[0]}...' "
          f"as measured")

if failures:
    print(f"{len(failures)} check(s) failed")
    sys.exit(1)
print("all document checks passed")
