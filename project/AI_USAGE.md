# AI usage

## Tool and scope

OpenAI Codex assisted in the shared local course repository. Assistance included
comments on project-owned C files, interface design, implementation of the AVL
record store and chained state-statistics table, moving-average reporting,
scenario parsing and application integration, Makefile rules, tests, fixture
oracles, and documentation. Codex also added shared clock/status helpers so the
unit tests exercise the same arithmetic and packing used in application output.
The original iom361 library and assignment were left unchanged in this project.

## Verification performed by the tool

Codex ran `make test` after each set of edits and built with GCC C11,
`-Wall -Wextra -Werror`. The completed suite contains eleven C programs plus two
shell suites. It checks required unit behaviors, independent scenario traces,
hand-derived averages, repeated state entries and tick conservation, parser
errors, UTC dates, and status fields. Expected traces were assembled from explicit
state intervals, rather than accepting captured executable output as truth.

AddressSanitizer/UndefinedBehaviorSanitizer verification uses a separate build.
The agent environment blocks LeakSanitizer under tracing, so the local workaround
is `ASAN_OPTIONS=detect_leaks=0 make sanitize`. This does not verify leaks; plain
`make sanitize` should also be run on a machine where LeakSanitizer is supported.
No commits or pushes were performed by Codex.

## One mistake and its correction

An earlier generated comment in `fsm.h` said `fsm_determine_event` was declared
but not yet defined in `fsm.c`, even after the implementation had been added.
That description was stale and misleading. Codex removed it after rereading the
implementation and replaced it with the actual enable/deadline contract. This
shows why comments and completion claims must be checked against current files,
not copied forward from a previous version.

## Student review

This file records assistance; it does not claim that generated work was written
unaided or that a student has already reviewed every line. The student remains
responsible for checking the diff, understanding and being able to modify the
code, and following the course's AI-use and submission rules. No personal review
or external-machine leak-check result has been invented here.
