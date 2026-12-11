#!/usr/bin/env python3
"""Follow the README on a fresh copy of the project (P10.10).

Clones the repository into a new folder, then runs every command in the
README's ```bash / ~~~bash blocks, in order, as a newcomer would, and
reports which worked. The commands are read from the README itself, so the
check follows the README as it is, not a copy of it.

Usage:
  scripts/clean_machine_check.py [--source URL_OR_PATH] [--keep]

  --source  what to clone (default: this repository's folder, so the
            commit checked out here is what gets checked; pass the GitHub
            URL to check what is published)
  --keep    keep the clone afterwards (printed at the end)

Two kinds of README line are changed, and the report says so:
  - "git clone ..." and "cd RubbleSim" are replaced by the clone made here;
  - commands that open the window (run_demo.sh <demo>, a bare --replay)
    get "--headless --ticks 240" added, so nothing appears on screen. They
    still load and run the same scenario or recording.

Set RUBBLESIM_PYTHON as the README says if python3 lacks jinja2; it is
passed through. Writes clean_machine_check.log in the clone, and exits 1
if any command failed.
"""

import argparse
import os
import pathlib
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
WINDOW_ARGS = "--headless --ticks 240"


def readme_commands(readme):
    """Every command line in the README's bash blocks, comments removed."""
    commands = []
    for block in re.findall(r"^(?:```|~~~)bash\n(.*?)^(?:```|~~~)", readme,
                            re.M | re.S):
        for line in block.splitlines():
            line = re.sub(r"\s+#.*$", "", line).strip()
            if line and not line.startswith("#"):
                commands.append(line)
    return commands


def opens_window(command):
    words = shlex.split(command.replace("$B", "B"))
    if "--headless" in words or "--list" in words:
        return False
    if words[0] == "scripts/run_demo.sh":
        return True
    # The binary with only a scenario or a recording: the window.
    return words[0] == "B" and len(words) == 3 and \
        words[1] in ("--replay", "--scenario")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", default=str(ROOT))
    parser.add_argument("--keep", action="store_true")
    args = parser.parse_args()

    base = pathlib.Path(tempfile.mkdtemp(prefix="rubblesim_clean."))
    clone = base / "RubbleSim"
    subprocess.run(["git", "clone", "--quiet", args.source, str(clone)],
                   check=True)
    commit = subprocess.run(["git", "-C", str(clone), "rev-parse", "--short",
                             "HEAD"], capture_output=True, text=True,
                            check=True).stdout.strip()
    print(f"cloned {args.source} at {commit} into {clone}")

    env = dict(os.environ)
    variables = {}
    log = open(clone / "clean_machine_check.log", "w")
    results = []
    for command in readme_commands((clone / "README.md").read_text()):
        if command.startswith("git clone") or command.startswith("cd "):
            results.append(("replaced", command, 0.0, "the clone made here"))
            continue
        assignment = re.fullmatch(r"([A-Z_]+)=(\S+)", command)
        if assignment:  # B=./build-release/rubblesim
            variables[assignment.group(1)] = assignment.group(2)
            env[assignment.group(1)] = assignment.group(2)
            results.append(("set", command, 0.0, ""))
            continue
        run = command
        note = ""
        if opens_window(command):
            run = f"{command} {WINDOW_ARGS}"
            note = "opens the window; run headless instead"
        print(f"==> {run}", flush=True)
        log.write(f"\n==> {run}\n")
        log.flush()
        start = time.monotonic()
        done = subprocess.run(run, shell=True, cwd=clone, env=env,
                              stdout=log, stderr=subprocess.STDOUT)
        seconds = time.monotonic() - start
        status = "ok" if done.returncode == 0 else f"FAIL ({done.returncode})"
        print(f"    {status} in {seconds:.1f} s", flush=True)
        results.append((status, run, seconds, note))
    log.close()

    print("\nSummary")
    for status, command, seconds, note in results:
        extra = f"  [{note}]" if note else ""
        print(f"  {status:<10} {seconds:7.1f} s  {command}{extra}")
    failed = [r for r in results if r[0].startswith("FAIL")]
    ran = [r for r in results if r[0] == "ok" or r[0].startswith("FAIL")]
    print(f"\n{len(ran) - len(failed)} of {len(ran)} commands worked; "
          f"log: {clone / 'clean_machine_check.log'}")
    if not args.keep and not failed:
        shutil.rmtree(base)
    elif failed or args.keep:
        print(f"clone kept at {clone}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
