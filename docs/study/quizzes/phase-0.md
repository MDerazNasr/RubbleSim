# Quiz: Phase 0 (foundation)

Answer each question out loud or on paper **before** reading the model answer.
Then mark it in the **You** line: `confident` or `shaky`, plus a note. Review the
shaky ones again later.

Lessons: [P0.1](../lessons/P0.1-check-python.md) ·
[P0.2](../lessons/P0.2-build-defaults.md) ·
[P0.3](../lessons/P0.3-split-core-and-app.md) ·
[P0.4](../lessons/P0.4-test-harness.md) ·
[P0.5](../lessons/P0.5-formatting.md) · [P0.6](../lessons/P0.6-tidy-repo.md) ·
[P0.7](../lessons/P0.7-build-script.md) ·
[P0.8](../lessons/P0.8-readme-status.md) · Concept note:
[build-systems.md](../concepts/build-systems.md)

## Big picture

**Q0.0** *Interview:* What is the difference between CMake and a compiler, and
what happens between `cmake -S . -B build` and a running program?

> CMake is a **build-system generator**: it reads `CMakeLists.txt`, finds the
> compiler, downloads dependencies (FetchContent) and writes build files
> (Makefiles) into `build/`. It compiles nothing itself. `cmake --build build`
> then runs those Makefiles: the **compiler** (Clang) turns each `.cpp` into an
> object file, and the **linker** joins the object files and libraries into the
> executable `build/rubblesim`.

You:

## P0.1 Check for Python's jinja2

**Q0.1a** Why is it better for a missing `jinja2` to fail during configure
rather than during the build?

> Configure runs first and the check prints one clear message naming the cause
> and the fix. Without it, the failure happens later inside GLAD's generator as
> a long Python traceback buried in build output, after time has been spent
> building other things. This is **fail fast**.

You:

**Q0.1b** In `if(NOT RUBBLESIM_JINJA2_RESULT EQUAL 0)`, what happens if you
delete `NOT`?

> The condition flips: configure stops with the "needs jinja2" error when
> jinja2 **is** installed (exit code 0), and passes silently when it is missing.
> The check would be exactly backwards.

You:

**Q0.1c** You configure once with `-DRUBBLESIM_PYTHON_EXECUTABLE=...`, then run
`cmake -S . -B build` without it. Which Python is used, and why?

> The one you gave the first time. `find_program` stores its result in the
> **cache** (`build/CMakeCache.txt`), and does not search again when the cache
> already has a value. The cache remembers settings between configure runs.

You:

## P0.2 Build defaults

**Q0.2a** You configure with `-DCMAKE_BUILD_TYPE=Release`, then run
`cmake -S . -B build`. Which build type is used, and why does `FORCE` not change
it?

> Release. The cache keeps `Release`, and the default-setting block only runs
> `if(NOT CMAKE_BUILD_TYPE ...)`, that is, when no type is set. `FORCE` only
> matters inside that block, where it replaces the empty entry `project()`
> created.

You:

**Q0.2b** Why are the warning flags put on our own targets with `PRIVATE`
instead of turned on for everything?

> We can fix warnings in our code, not in GLFW's or GLAD's. Global warnings
> would bury ours in noise. `PRIVATE` means the flags build this target only and
> are not passed to anything that links it. With zero warnings in our code, any
> new one stands out.

You:

**Q0.2c** You want to know how many boxes the simulation handles at 60 FPS.
Which build type do you measure, and why?

> Release (`-O3 -DNDEBUG`): optimized and without `assert` checks. Debug can be
> 5–20× slower and distorts where time goes. Never benchmark Debug.

You:

## P0.3 Split core and app

**Q0.3a** Why must `glm::glm` be `PUBLIC` on `rubblesim_core`?

> Core headers such as `Transform.h` include GLM. Anything that includes a core
> header (the app, the tests) must therefore find GLM's headers too. `PUBLIC`
> passes that requirement on to whoever links the core; `PRIVATE` would make
> them fail to compile.

You:

**Q0.3b** What is the difference between a compile error and a link error?
Which one happens if the app forgets to link the core?

> The compiler works on one `.cpp` at a time and only needs **declarations**
> (from headers). The linker joins all object files and must find each
> function's **definition**. If the app does not link the core, everything
> compiles (the header declares `versionString()`), but the link fails:
> `Undefined symbols ... rubblesim::versionString()`.

You:

**Q0.3c** *Interview:* Why split simulation from rendering into separate
libraries?

> Tests and benchmarks can run the simulation with no window or GPU (including
> on CI servers). The core cannot call OpenGL because it doesn't link it, which
> enforces one-way data flow: simulation → renderer. The core also compiles once
> and is reused by the app, tests and benchmarks.

You:

## P0.4 Test harness

**Q0.4a** How does doctest find a `TEST_CASE` you never call?

> Each `TEST_CASE` macro creates a static object whose constructor registers the
> test in a global list **before `main()` runs**. doctest's `main()` (generated
> once, in `test_main.cpp`) then runs everything in that list.

You:

**Q0.4b** What decides whether CTest marks a test as passed?

> The exit code of the test command: 0 is a pass, anything else a failure.
> doctest's `main()` returns non-zero if any `CHECK` failed.

You:

**Q0.4c** *Interview:* Why should the test executable not link OpenGL?

> The tests check simulation logic, which must not depend on a GPU. Linking only
> the core proves that, and lets tests run anywhere. If a test ever needs
> OpenGL, graphics code has leaked into the core.

You:

## P0.5 Formatting

**Q0.5a** Can clang-format change what a program does? Why is include sorting
the one exception worth thinking about?

> It only changes whitespace and layout, so normally no. But it sorts
> `#include` lines, and some headers depend on order: GLAD must be included
> before GLFW's OpenGL headers. RubbleSim defines `GLFW_INCLUDE_NONE` so GLFW
> includes no GL headers, which makes the sorted order safe.

You:

**Q0.5b** Why is a pointer written `const char *source` in this repo?

> The LLVM style attaches `*` to the name. It matches C++ grammar: in
> `char* a, b;` only `a` is a pointer. The type reads "pointer to const char":
> the text can't be changed through `source`.

You:

## P0.6 Tidy the repo

**Q0.6a** Why did the `.DS_Store` files stay tracked even though `.gitignore`
listed them?

> `.gitignore` only affects **untracked** files. Files already committed stay
> tracked until you remove them from the index.

You:

**Q0.6b** What is the difference between `git rm` and `git rm --cached`?

> `git rm` removes the file from the index and deletes it from disk.
> `--cached` removes it from the index only (git stops tracking it) and leaves
> the file on disk.

You:

## P0.7 Build script

**Q0.7a** What would happen without `set -e` if the build failed?

> The script would carry on: `ctest` would run the **old** test binary and could
> report success, and the script could exit 0. `set -e` stops at the first
> failing command so a failure is never hidden.

You:

**Q0.7b** Why build Debug and Release in separate folders?

> Each build folder has one cache with one `CMAKE_BUILD_TYPE`. Separate folders
> keep both builds ready without full rebuilds when switching, and you can't
> accidentally benchmark a Debug binary.

You:

## P0.8 README status

**Q0.8a** Why does the README name `jinja2` even though CMake checks for it?

> People read the prerequisites before building; telling them up front saves a
> failed configure. The CMake check is the safety net for those who skip it.

You:

**Q0.8b** *Interview:* "I cloned your repo; how do I build and run it?" Answer
in under 30 seconds.

> "You need CMake 3.20+, a C++20 compiler and Python 3 with jinja2. Run
> `scripts/build.sh`: it checks formatting, configures, fetches pinned
> dependencies, builds and runs the tests. Then run `./build/rubblesim`."

You:
