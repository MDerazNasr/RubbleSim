#!/usr/bin/env python3
"""Render the plan, understanding levels and current lesson into .herdr/output/.

The checkboxes in docs/PLAN.md are the only source of task progress;
docs/interview/understanding.md holds the understanding level per task. Run this
after ticking a task, writing a lesson or updating a level:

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
LESSONS = ROOT / "docs" / "lessons"
UNDERSTANDING = ROOT / "docs" / "interview" / "understanding.md"
OUTPUT = ROOT / ".herdr" / "output"

PHASE = re.compile(r"^## Phase (\d+) — (.+?) \((\d+) h\)$")
TASK = re.compile(r"^- \[([ xX])\] \*\*(P\d+\.\d+) (.+?)\*\* — (.+)$")
SCHEDULE = re.compile(r"^\| (\d+) \|.*\| (\d{4}-\d{2}-\d{2}) \|$")
LEVEL = re.compile(r"^\| (P\d+\.\d+) \| (\w+) \| (L\d) \| (L\d|—) \| (.*) \|$")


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


def read_levels():
    """Map task id to (target, reached, note) from the understanding table."""
    if not UNDERSTANDING.exists():
        return {}
    levels = {}
    for line in UNDERSTANDING.read_text(encoding="utf-8").splitlines():
        if match := LEVEL.match(line):
            levels[match[1]] = (match[3], match[4], match[5].strip())
    return levels


def label(task):
    return f"{task['id']} {task['title']}" + (" [core]" if task["core"] else "")


def understanding_block(levels):
    """Checklist of assessed tasks: ok when the reached level meets the target."""
    items = []
    for task_id, (target, reached, note) in levels.items():
        met = reached != "—" and int(reached[1]) >= int(target[1])
        items.append(
            {
                "text": f"{task_id}: {reached} of {target}",
                "status": "ok" if met else "warn" if reached != "—" else "pending",
                "note": note,
            }
        )
    return {"type": "checklist", "title": "Understanding (target L2 plumbing, L4 core)", "items": items}


def dashboard(phases, targets, levels):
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
                    "label": "At target level",
                    "value": f"{sum(r != '—' and int(r[1]) >= int(g[1]) for g, r, _ in levels.values())}/{len(levels)}",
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
    if levels:
        blocks.append(understanding_block(levels))
    blocks.append({"type": "jobs", "title": "All phases (click to expand)", "items": jobs})
    return {"title": "RubbleSim plan", "blocks": blocks}


def write(path, text):
    """Replace a file in one step, so the dashboard never reads half of it."""
    temporary = path.parent / f".{path.name}.tmp"
    temporary.write_text(text, encoding="utf-8")
    os.replace(temporary, path)


def publish_lesson(phases):
    """Copy the lesson for the next unfinished task, if one has been written."""
    target = OUTPUT / "lesson.md"
    task = next((t for p in phases for t in p["tasks"] if not t["done"]), None)
    matches = sorted(LESSONS.glob(f"{task['id']}-*.md")) if task else []
    if not matches:
        target.unlink(missing_ok=True)
        return None
    write(target, matches[0].read_text(encoding="utf-8"))
    return target


def main():
    text = PLAN.read_text(encoding="utf-8")
    phases, targets = parse(text)
    OUTPUT.mkdir(parents=True, exist_ok=True)

    full_plan = OUTPUT / "plan.md"
    write(full_plan, text)
    write(
        OUTPUT / "status.json",
        json.dumps(dashboard(phases, targets, read_levels()), indent=2, ensure_ascii=False) + "\n",
    )
    lesson = publish_lesson(phases)

    # The dashboard shows the newest file by default: the current lesson if there
    # is one, otherwise the overview.
    newest_first = [p for p in (lesson, OUTPUT / "status.json", full_plan) if p]
    now = time.time()
    for rank, path in enumerate(newest_first):
        os.utime(path, (now - 5 * rank, now - 5 * rank))

    tasks = [t for p in phases for t in p["tasks"]]
    print(f"{sum(t['done'] for t in tasks)}/{len(tasks)} tasks done across {len(phases)} phases")
    print("lesson published" if lesson else "no lesson for the next task yet")


if __name__ == "__main__":
    main()
