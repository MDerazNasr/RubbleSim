# Build systems: from source files to a running program

## The problem

Your computer cannot run `.cpp` files. A CPU runs **machine code**: numbered
instructions for that specific processor. Something has to turn text into machine
code, and for a real project that means hundreds of files, several libraries and
different settings for debugging and for speed.

## The pipeline, step by step

1. **Preprocessor.** Handles lines starting with `#`. `#include "x.h"` pastes the
   contents of `x.h` in place. `#pragma once` stops a header being pasted twice.
2. **Compiler** (Apple Clang here). Turns one `.cpp` file, plus everything it
   included, into one **object file** (`.o`) of machine code. Each `.cpp` is
   compiled separately: a **translation unit**.
3. **Linker.** Joins all object files and libraries into one executable. If
   `main.cpp` calls `Application::run()` and that function lives in
   `Application.o`, the linker connects the call to the code.

A **declaration** (in a header) promises "this exists". A **definition** (in a
`.cpp`) provides it. Compile errors usually mean the promise is wrong; "undefined
symbol" link errors mean a promise was never kept.

## Where CMake fits

The compiler only knows how to build one file with the flags it is given. A
**build system** decides which files to compile, with which flags, in which
order, and recompiles only what changed. CMake is a **build system generator**:

| Command | What happens |
| --- | --- |
| `cmake -S . -B build` | **Configure.** Read `CMakeLists.txt`, find the compiler, download dependencies, write Makefiles into `build/`. Settings are remembered in `build/CMakeCache.txt` |
| `cmake --build build` | **Build.** Run those Makefiles: compile changed files, then link |
| `./build/rubblesim` | Run the result |

### Targets

A **target** is one thing CMake builds: an executable (`add_executable`) or a
library (`add_library`). Settings attach to targets: include folders, linked
libraries, compiler flags. `PRIVATE` means "for building this target only";
`PUBLIC` also passes the setting to anything that links to it.

### The cache

`CMakeCache.txt` remembers choices between runs, so you don't repeat
`-DCMAKE_BUILD_TYPE=Release` every time. A plain `set(... CACHE ...)` never
overwrites an existing entry; `FORCE` does.

## Build types and flags

| Type | Flags | Use |
| --- | --- | --- |
| Debug | `-g` | Writing and debugging code: the debugger can map machine code back to source lines |
| Release | `-O3 -DNDEBUG` | Measuring speed; `assert()` checks are removed |

Never judge performance from a Debug build: it can be 5–20× slower.

**Warnings** (`-Wall -Wextra`) flag code that is legal but suspicious. Keep the
count at zero so a new one stands out.

## Dependencies

RubbleSim uses `FetchContent` to download GLFW (windows and input), GLAD (loads
OpenGL functions) and GLM (vector and matrix maths) at configure time, pinned to
exact versions so every build uses the same code.

## How to say it in an interview

> "CMake generates the build: at configure time it finds the toolchain, fetches
> pinned dependencies and writes Makefiles; the build step compiles each
> translation unit to an object file and links them. I default to Debug for
> development, enable warnings only on my own targets, and only benchmark
> Release builds. I also fail fast at configure time if a tool the build needs is
> missing, so the error names the fix."

Likely follow-ups: difference between compiling and linking; what a header is
for; why `PRIVATE` vs `PUBLIC`; why Debug is slow.
