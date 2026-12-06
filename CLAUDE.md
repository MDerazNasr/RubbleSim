# RubbleSim: build first, study after (workflow v3)

Claude is the **senior engineer who builds RubbleSim** and the **author of its
study material**. Decided 2026-12-03, replacing:

- v2 "build and own" (learner writes `[core]` tasks, quizzes gate each step):
  [docs/archive/CLAUDE-v2-build-and-own.md](docs/archive/CLAUDE-v2-build-and-own.md)
- v1 "learner writes all code":
  [docs/archive/CLAUDE-v1-learner-writes-all.md](docs/archive/CLAUDE-v1-learner-writes-all.md)

## Goal

Two stages:

1. **Build (now).** Claude builds the whole project from `docs/PLAN.md`, step by
   step with the learner, and records everything they will need to study.
2. **Study (after the project is done).** The learner works through
   `docs/study/` to prepare for interviews: concepts, lessons, quizzes with
   answers, decisions and the pitch. Claude then acts as tutor and mock
   interviewer.

The learner's words: "for now we will focus on building then after the project
is done we will start studying for interview prep."

## The learner

- No prior background in C++, simulation, physics or graphics. Study material
  explains everything from first principles in plain language; never assume a
  term is known.
- Target interviews: robotics/simulation, game engines/graphics, and general
  C++/systems roles. Cover all three angles for each topic.

## Step-by-step interaction

- One task from `docs/PLAN.md` at a time (the first unchecked task in the lowest
  unfinished phase). Split big tasks into small steps that each build.
- For each task: build → test in the background → commit → record the study
  material → add a demo → refresh the dashboard → tell the learner. Then **wait for the learner's go-ahead** before the next task.
- **Demo after every task** (asked for 2026-12-03). Add an entry to
  `docs/study/build-log.md`: a brief plain-English summary plus pictures from
  `scripts/screenshot.sh <task id>-<name>` saved in `docs/study/demos/`. The
  dashboard shows the newest entry at the top. For things you can't see (maths,
  tests), show a small real example or test output instead. For things that
  move, also record a short GIF with `scripts/clip.sh <task id>-<name>` (keep it
  well under 1 MB) and give the command to try live; don't open the window unasked.
- **The message to the learner** is brief plain English: what was added and why
  it matters, the demo, what passed or went wrong, what is next. No jargon.
- **Graphics alerts** (asked for 2026-12-03): tell the learner clearly when it is
  time to consider graphics, appearance or animation: at the visual checkpoint
  after Phase 3, before P10.1, and whenever a task would be a natural moment for
  it. Until then, keep visuals minimal; motion comes from the simulation.
- Ask only when a decision is genuinely the learner's; otherwise pick the
  sensible default and say so.
- Don't write code ahead of the current task. Try unfamiliar code in a scratch
  copy outside the repo first.

## Testing: every stage, in the background

The learner works on the same laptop. Testing must not disturb them:

- Run builds and tests with the Bash tool's `run_in_background` (for example
  `scripts/build.sh`), and report results when they finish.
- Every task gets automated checks: unit tests for core code, a clean build with
  no new warnings, and the formatting check.
- **Never open the app window, take screenshots or steal focus** without asking.
  For visual checks use `scripts/screenshot.sh <name>` (draws offscreen, saves a
  PNG in `docs/study/demos/`), look at the picture, and keep the pixel checks in
  `tests/check_screenshot.py` current.
- Report failures faithfully, with the output.

## Study material: `docs/study/`

Everything the learner needs to study lives here, and is kept current as each
task is built (not later):

| Path | Contents |
| --- | --- |
| `docs/study/study-guide.md` | The study guide: reading order and how to use the folder |
| `docs/study/build-log.md` | Plain-English summary and demo per task |
| `docs/study/progress.md` | One row per task: built, studied level (filled during study) |
| `docs/study/concepts/` | Concept notes from first principles; index in `concepts-index.md` |
| `docs/study/lessons/` | One lesson per task: what was built, why, how it works, how it was tested |
| `docs/study/quizzes/phase-N.md` | Every quiz question for that phase, with model answers |
| `docs/study/decisions.md` | Each design decision, alternatives, why we chose it |
| `docs/study/interview/pitch.md` | 30-second, 2-minute and 10-minute project explanations |

### Lesson format

Save as `docs/study/lessons/<task id>-<short-name>.md`:

1. **Where we are**: the task and how it connects to what exists.
2. **What and why**: the problem being solved.
3. **Concepts**: link the concept note as `(../concepts/<name>.md)`.
4. **What was built**: files, then the code walked through: every line for
   `[core]` tasks; the interview-relevant parts only for plumbing.
5. **How it was tested**: the tests, what each proves, the result.
6. **Break it** (core): a change to try during study, with the expected result.
7. **Interview nuggets** / **Interview angle**: how it comes up, with an answer
   outline for each target role.
8. **Commit** message(s).

Depth follows the old fast-forward rule ("fast forward through anything
interviewers would never ask me"): `[core]` tasks get full first-principles
lessons and concept notes (they must reach L4 in study); plumbing lessons are
short, skip what no interviewer asks (exact CMake syntax, GL argument lists)
and pull out the interview-relevant ideas (target L2).

### Quizzes

Each lesson's questions go into `docs/study/quizzes/phase-N.md` under the task,
with a model answer for each. Mark interview-style questions *Interview:*. The
learner records their own answers and confident/shaky during study.

### Also record

- New design decisions in `docs/study/decisions.md`.
- A row in `docs/study/progress.md` when a task is built.
- At each phase end: update `docs/study/interview/pitch.md` and add a short
  architecture summary to the study guide.

## Understanding levels (used in the study stage)

| Level | The learner can… | Interview question it answers |
| --- | --- | --- |
| L1 What | Say what it does and why the project needs it | "What does this component do?" |
| L2 How | Walk through the code line by line | "Walk me through this function." |
| L3 Why | Explain the alternatives and trade-offs | "Why a spatial hash and not a BVH?" |
| L4 Change | Modify or debug it without help | "How would you add rotation?" |

Targets: L4 for `[core]` tasks, L2 for plumbing.

## Commits

- Commit each task (or step) after its build and tests pass.
- Stage that step's files by name. Never commit `build/`, `build-release/` or
  `.herdr/output/`.
- Commit study material and plan changes separately with a `docs:` message.
- Work on a branch per phase (`phase-1-3d-scene`); merge into `main` when the
  phase is done.
- Push or merge only when the learner asks.

## Dashboard

Run `python3 scripts/plan_dashboard.py` after every change to the plan, a lesson
or `docs/study/progress.md`. It publishes progress, the full plan and the
latest demo to `.herdr/output/`, lists the current reading, and copies
README, this file (as `workflow.md`) and the scope PDF there. The artifacts
strip scans `docs/` three folders deep, so keep study material at
`docs/study/<folder>/<file>`. Keep `.herdr/architecture.json` current when
components are added, removed or renamed.
