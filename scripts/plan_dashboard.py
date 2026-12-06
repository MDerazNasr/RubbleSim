#!/usr/bin/env python3
"""Render the plan, build/study progress and latest demo into .herdr/output/.

It also keeps the learner's reading material easy to reach from the dashboard's
artifacts strip, which lists files in docs/ and .herdr/output/, newest first:
root documents the strip does not scan (README, the scope PDF, the workflow in
CLAUDE.md) are copied into .herdr/output/, and the documents for the latest
task are touched so they sort to the front.

The checkboxes in docs/PLAN.md are the only source of task progress;
docs/study/progress.md records which tasks are built and, in the study stage,
the level reached. Run this after ticking a task, writing a lesson or updating
progress:

    python3 scripts/plan_dashboard.py
"""

import json
import os
import re
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PLAN = ROOT / "docs" / "PLAN.md"
STUDY = ROOT / "docs" / "study"
LESSONS = STUDY / "lessons"
CONCEPTS = STUDY / "concepts"
QUIZZES = STUDY / "quizzes"
PROGRESS = STUDY / "progress.md"
BUILD_LOG = STUDY / "build-log.md"

# Root documents copied into .herdr/output/ (source, name in the dashboard).
ROOT_DOCS = [
    (ROOT / "README.md", "README.md"),
    (ROOT / "CLAUDE.md", "workflow.md"),
    (ROOT / "RubbleSim Project Scope.pdf", "RubbleSim Project Scope.pdf"),
]
# Always-useful references, listed after the current task's reading.
STANDING_DOCS = [
    STUDY / "study-guide.md",
    STUDY / "build-log.md",
    STUDY / "progress.md",
    STUDY / "decisions.md",
    STUDY / "interview" / "pitch.md",
    CONCEPTS / "concepts-index.md",
    ROOT / "docs" / "PLAN.md",
]
DEMO_IMAGE = re.compile(r"^!\[(.*?)\]\((demos/[^)]+)\)$", re.M)
# Animations are linked, not embedded, in the build log: "Animation: [x.gif](demos/x.gif)."
DEMO_ANIMATION = re.compile(r"\[([^\]]+\.gif)\]\((demos/[^)]+\.gif)\)")
CONCEPT_LINK = re.compile(r"\(\.\./concepts/([\w-]+\.md)\)")
OUTPUT = ROOT / ".herdr" / "output"

PHASE = re.compile(r"^## Phase (\d+) — (.+?) \((\d+) h\)$")
TASK = re.compile(r"^- \[([ xX])\] \*\*(P\d+\.\d+) (.+?)\*\* — (.+)$")
SCHEDULE = re.compile(r"^\| (\d+) \|.*\| (\d{4}-\d{2}-\d{2}) \|$")
PROGRESS_ROW = re.compile(r"^\| (P\d+\.\d+) \| (\w+) \| (yes|no) \| (L\d|—) \| (.*) \|$")


def parse(text):
    phases, targets, current = [], {}, None
    for number, line in enumerate(text.splitlines(), start=1):
        if match := SCHEDULE.match(line):
            targets[int(match[1])] = match[2]
        elif match := PHASE.match(line):
            current = {
                "number": int(match[1]),
                "name": match[2],
                "hours": int(match[3]),
                "tasks": [],
                "done_when": "",
            }
            phases.append(current)
        elif line.startswith("## "):
            current = None
        elif line.startswith("- ["):
            match = TASK.match(line)
            if not match or current is None:
                sys.exit(f"{PLAN.name}:{number}: task line is not in the expected format")
            current["tasks"].append(
                {
                    "done": match[1] != " ",
                    "id": match[2],
                    "title": match[3],
                    "core": match[4].startswith("[core]"),
                }
            )
        elif current and line.startswith("**Done when:**"):
            current["done_when"] = line.removeprefix("**Done when:**").strip()

    if not phases or any(not phase["tasks"] for phase in phases):
        sys.exit(f"{PLAN.name}: every phase needs at least one task")
    return phases, targets


def read_progress():
    """Map task id to (type, built, studied level) from the progress table."""
    if not PROGRESS.exists():
        return {}
    rows = {}
    for line in PROGRESS.read_text(encoding="utf-8").splitlines():
        if match := PROGRESS_ROW.match(line):
            rows[match[1]] = (match[2], match[3] == "yes", match[4])
    return rows


def label(task):
    return f"{task['id']} {task['title']}" + (" [core]" if task["core"] else "")


def dashboard(phases, targets, progress):
    tasks = [task for phase in phases for task in phase["tasks"]]
    done = sum(task["done"] for task in tasks)
    hours_left = sum(
        phase["hours"] * sum(not t["done"] for t in phase["tasks"]) / len(phase["tasks"])
        for phase in phases
    )
    active = next(
        (p for p in phases if not all(t["done"] for t in p["tasks"])), None
    )

    jobs = []
    for phase in phases:
        count = sum(t["done"] for t in phase["tasks"])
        total = len(phase["tasks"])
        if count == total:
            status = "done"
        elif phase is active:
            status = "running"
        else:
            status = "pending"
        lines = [
            f"{'✓' if t['done'] else '○'} {label(t)}" for t in phase["tasks"]
        ]
        target = targets.get(phase["number"])
        note = f"{count}/{total} tasks · {phase['hours']} h"
        if target:
            note += f" · by {target}"
        jobs.append(
            {
                "name": f"Phase {phase['number']}: {phase['name']}",
                "status": status,
                "progress": count / total,
                "note": note,
                "details": "\n".join(lines) + f"\n\nDone when: {phase['done_when']}",
            }
        )

    blocks = [
        {
            "type": "stats",
            "items": [
                {"label": "Tasks done", "value": f"{done}/{len(tasks)}", "status": "info"},
                {
                    "label": "Current phase",
                    "value": str(active["number"]) if active else "Complete",
                    "status": "running" if active else "done",
                },
                {"label": "Est. hours left", "value": f"{hours_left:.0f}", "status": "info"},
                {
                    "label": "Studied (after build)",
                    "value": f"{sum(s != '—' for _, _, s in progress.values())}/{len(progress)}",
                    "status": "info",
                },
                {
                    "label": "Phase target",
                    "value": targets.get(active["number"], "—") if active else "—",
                    "status": "info",
                },
            ],
        }
    ]
    if active:
        pending = [t for t in active["tasks"] if not t["done"]]
        blocks.append(
            {
                "type": "checklist",
                "title": f"Next up: {active['name']}",
                "items": [
                    {
                        "text": label(t),
                        "status": "running" if i == 0 else "pending",
                    }
                    for i, t in enumerate(pending)
                ],
            }
        )
        blocks.append(
            {"type": "markdown", "text": f"**Done when:** {active['done_when']}"}
        )
    blocks.append({"type": "jobs", "title": "All phases (click to expand)", "items": jobs})
    return {"title": "RubbleSim plan", "blocks": blocks}


def latest_lesson(phases):
    """The lesson of the most recently built task, or None."""
    done = [t for p in phases for t in p["tasks"] if t["done"]]
    matches = sorted(LESSONS.glob(f"{done[-1]['id']}-*.md")) if done else []
    return matches[0] if matches else None


def demo_blocks():
    """The last build log entry: its summary, then its pictures."""
    entries = re.split(r"^## ", BUILD_LOG.read_text(encoding="utf-8"), flags=re.M)[1:]
    if not entries:
        return []
    entry = entries[-1]
    summary = DEMO_IMAGE.sub("", entry).strip()
    blocks = [{"type": "markdown", "text": f"## Latest: {summary}"}]
    for caption, path in DEMO_IMAGE.findall(entry):
        image = STUDY / path
        if not image.exists():
            sys.exit(f"{BUILD_LOG.name}: missing picture {path}")
        blocks.append({"type": "image", "path": str(image), "caption": caption})
    for name, path in DEMO_ANIMATION.findall(entry):
        animation = STUDY / path
        if not animation.exists():
            sys.exit(f"{BUILD_LOG.name}: missing animation {path}")
        blocks.append({"type": "image", "path": str(animation),
                       "caption": f"Animation: {name}"})
    return blocks


def reading_list(lesson, phase):
    """Documents for the latest task: the lesson, the concept notes it links,
    the phase quiz, then the standing references. Only files that exist."""
    docs = []
    if lesson:
        docs.append(lesson)
        for name in dict.fromkeys(CONCEPT_LINK.findall(lesson.read_text(encoding="utf-8"))):
            docs.append(CONCEPTS / name)
    if phase is not None:
        docs.append(QUIZZES / f"phase-{phase}.md")
    docs += STANDING_DOCS
    return [d for d in dict.fromkeys(docs) if d.exists()]


def reading_block(docs):
    return {
        "type": "checklist",
        "title": "Study material for the latest task (open from Artifacts below)",
        "items": [
            {"text": d.name, "status": "info", "note": str(d.relative_to(ROOT))}
            for d in docs
        ],
    }


def write(path, text):
    """Replace a file in one step, so the dashboard never reads half of it."""
    temporary = path.parent / f".{path.name}.tmp"
    temporary.write_text(text, encoding="utf-8")
    os.replace(temporary, path)


def publish_root_docs():
    """Copy root documents the artifacts strip does not scan."""
    copies = []
    for source, name in ROOT_DOCS:
        if source.exists():
            target = OUTPUT / name
            temporary = OUTPUT / f".{name}.tmp"
            temporary.write_bytes(source.read_bytes())
            os.replace(temporary, target)
            copies.append(target)
    return copies


def main():
    text = PLAN.read_text(encoding="utf-8")
    phases, targets = parse(text)
    OUTPUT.mkdir(parents=True, exist_ok=True)

    full_plan = OUTPUT / "plan.md"
    write(full_plan, text)
    source = latest_lesson(phases)
    active = next((p for p in phases if not all(t["done"] for t in p["tasks"])), None)
    reading = reading_list(source, active["number"] if active else None)
    status = dashboard(phases, targets, read_progress())
    status["blocks"][1:1] = demo_blocks() + [reading_block(reading)]
    updated = time.strftime("%Y-%m-%d %H:%M")
    status["blocks"].insert(0, {"type": "markdown", "text": f"*Updated {updated}*"})
    write(OUTPUT / "status.json", json.dumps(status, indent=2, ensure_ascii=False) + "\n")
    # Lessons are read from docs/; remove the copy older versions published.
    (OUTPUT / "lesson.md").unlink(missing_ok=True)
    root_docs = publish_root_docs()

    # Newest first in the dashboard. The output panel shows its newest file,
    # so status.json comes first; the artifacts strip lists the reading next, then
    # the root documents. Changing a file's modified time does not change git.
    newest_first = [OUTPUT / "status.json", full_plan]
    newest_first += reading + root_docs
    now = time.time()
    for rank, path in enumerate(newest_first):
        os.utime(path, (now - rank, now - rank))

    tasks = [t for p in phases for t in p["tasks"]]
    print(f"{sum(t['done'] for t in tasks)}/{len(tasks)} tasks done across {len(phases)} phases")
    print(f"latest lesson: {source.name if source else 'none'}")


if __name__ == "__main__":
    main()
