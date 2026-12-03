# Question bank

Every question asked in a gate quiz, review or mock interview. Session reviews
draw from here, weighted toward **shaky** answers.

Status: `open` (not answered yet), `shaky` (partly right or unsure), `confident`.

## Build system (P0.1, P0.2)

| # | Question | Status | Learner's answer (summary) |
| --- | --- | --- | --- |
| B1 | Why is it better for a missing `jinja2` to fail during configure rather than during the build? | open | |
| B2 | In the jinja2 check, what would happen if you deleted the word `NOT`? | open | |
| B3 | You configure once with `-DRUBBLESIM_PYTHON_EXECUTABLE=...`, then run `cmake -S . -B build` without it. Which Python is used, and why? | open | |
| B4 | You configure with `-DCMAKE_BUILD_TYPE=Release`, then run `cmake -S . -B build`. Which build type is used, and why does `FORCE` not change it? | open | |
| B5 | Why do we put warning flags on our own target with `PRIVATE` instead of turning them on for everything? | open | |
| B6 | You want to know how many boxes the simulation handles at 60 FPS. Which build type do you measure, and why? | open | |
| B7 | *Interview:* What is the difference between CMake and a compiler, and what happens between `cmake -S . -B build` and a running binary? | open | |

## Rendering basics and C++ resource management (P1.1)

| # | Question | Status | Learner's answer (summary) |
| --- | --- | --- | --- |
| R1 | What do the vertex shader and the fragment shader each do, and what happens between them? | open | |
| R2 | Why do shader errors show up when the app starts rather than when C++ compiles? | open | |
| C1 | What is RAII? Give an example from RubbleSim. | open | |
| C2 | Why is `Shader` move-only? What goes wrong if it can be copied? | open | |
| C3 | What is the rule of five? | open | |
| C4 | Why mark a move constructor `noexcept`? | open | |
| C5 | `std::optional` vs exceptions vs an "invalid" object for reporting failure: trade-offs? | open | |
| R3 | What are a VBO, an EBO and a VAO? Which one stores the vertex layout? | open | |
| R4 | Why draw with indices? Why does a cube with flat faces still need 24 vertices? | open | |
| R5 | What are stride and offset in a vertex layout? | open | |
| R6 | Why do all boxes share one unit-cube mesh? | open | |
| R7 | What is a normal? Why can't a flat-shaded cube share its 8 corners? | open | |
| R8 | What is winding order, how does the cross product reveal it, and what is back-face culling? | open | |
