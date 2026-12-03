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
