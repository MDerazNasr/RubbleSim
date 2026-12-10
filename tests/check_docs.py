"""Check the technical documents (P10.5) against the repository.

Usage: check_docs.py <repository>

  - docs/architecture.md, collision_system.md, replay_system.md (P10.5),
    results.md and limitations.md (P10.6) exist, and the README links to
    them;
  - every relative link in them points at a file that exists, and every
    #anchor at a heading that exists;
  - every module they name in backticks (`replay/StateHash`, `sim/`...)
    exists under include/rubblesim/ or src/;
  - the numbers they quote are the code's own: each pair below is a
    phrase in a document and the line in the code that sets it. Change a
    default and this fails until the document says the new value.
"""

import pathlib
import re
import sys

repo = pathlib.Path(sys.argv[1])
docs = repo / "docs"
names = ["architecture.md", "collision_system.md", "replay_system.md",
         "results.md", "limitations.md"]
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

if failures:
    print(f"{len(failures)} check(s) failed")
    sys.exit(1)
print("all document checks passed")
