# Thermostat with hysteresis — ECE 361 Project 5

This C11 program replays temperature, humidity, and SYSTEM_ON inputs through the
unchanged iom361 hardware model. A table-driven FSM controls heating/cooling and
a 120-second compressor lockout. Records go into an AVL tree, state statistics
into a three-bucket chained hash table, and report mode computes moving averages.

## Build and run

From `ECE-361/project/` in the full course repository:

```sh
make
./thermostat scenarios/normal_operation.txt
./thermostat scenarios/report.txt --report
```

GCC builds with `-std=c11 -Wall -Wextra -Werror`. The build links the original
`../hw01/bits.c` field helpers and `-lm`; no downloaded packages are needed.

## Scenario format

```text
# UTC start, followed by elapsed tick / Celsius / percent RH / hex switches
start 1791273600
0 19.5 45.0 0x1
2 21.5 45.0 0x1
```

Tick zero is required, later ticks increase strictly, values hold between rows,
and the final listed tick is included. `#` comments and blank lines are allowed.
Only switch bit 0 enables the thermostat. Each tick prints its post-transition
state, rounded readings, LEDs, and packed status; `--report` prints only averages
on each tenth reading after the default 30-reading window fills. Errors go to
stderr and produce a failing exit status. Earlier trace output can be partial
if a late input error is discovered.

## Test and clean

```sh
make test
make sanitize
make clean
```

`make test` runs eleven C test programs and two shell suites (13 totals). The
seven required fixture pairs are compared byte-for-byte, and additional tests
cover clock dates/overflow, all status combinations, AVL ordering, collision
chains, report windows, sensor errors, overrides, and input validation.

In the traced agent environment, LeakSanitizer is unavailable. To run address
and undefined-behavior checks there:

```sh
ASAN_OPTIONS=detect_leaks=0 make sanitize
```

Use plain `make sanitize` on a machine that supports LeakSanitizer to include
leak checks. Generated normal/sanitized artifacts are kept separate. `make clean`
removes artifacts owned by this Makefile; it does not remove source fixtures.

## Reading the implementation

| Files | Responsibility |
|---|---|
| `main.c` | Scenario parsing, replay, register writes, module orchestration, cleanup. |
| `sensor.[ch]` | Read hardware and round temperature/humidity. |
| `fsm.[ch]` | Events, transition table, actions, stored compressor deadline. |
| `clock.[ch]` | Checked timestamp addition and shared UTC formatting. |
| `status.[ch]` | Pack/unpack five defined bits using HW1 helpers. |
| `store.[ch]` | Own timestamp-keyed record copies in a balanced BST. |
| `aux.[ch]` | Count state ticks and temperature extrema using three chained buckets. |
| `report.[ch]` | Visit the store and emit moving averages using a circular buffer. |
| `scenarios/` | Seven input files and independently constructed expected outputs. |
| `tests/` | Unit, module-integration, and command-line regression checks. |

`Pseudocode` explains every stage from input tokens to output and memory cleanup.
`SPEC.md` records decisions, the transition table/diagram, layouts, complexity,
the report definition, and the 2038 answer. `AI_USAGE.md` records assistance and
verification. `ASSIGNMENT.md` is the original assignment, kept unchanged.
