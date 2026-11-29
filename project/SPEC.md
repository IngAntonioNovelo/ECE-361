## Application replay and outputs

`./thermostat scenario.txt` prints one post-transition trace per tick;
`./thermostat scenario.txt --report` prints only moving-average report lines.
Scenario files accept blank lines and `#` comments, including inline comments.
The first data line must be `start` followed by a nonnegative Unix timestamp.
Rows contain a nonnegative decimal tick, finite temperature and humidity, and
a hexadecimal 32-bit switch word. Tick zero is required; subsequent ticks must
increase strictly. Inputs hold between rows, and replay ends after processing
the final listed tick (inclusive). Malformed input or failed I/O exits nonzero;
streaming replay may already have emitted valid earlier trace lines.

Each tick injects scenario inputs, reads sensor/switch registers, applies the
FSM transition, writes actuator and RGB outputs, stores a record, and updates
state statistics once. Timestamps are UTC. Timestamp arithmetic is checked and
must leave room for the 120-second compressor deadline. iom361's console display
is disabled so it cannot mix with trace or report output.

The status word uses bits 0-1 for state, bit 2 for furnace, bit 3 for compressor,
and bit 4 for system enable. All other bits are zero. Packing uses HW1's
`set_field` and extraction uses `get_field`; the original HW1 source is linked
without modification. The RGB LED is enabled in every state: OFF is dim white
(32,32,32), HEATING red (255,0,0), COOLING blue (0,0,255), and LOCKOUT yellow
(255,255,0). Diagnostics go to stderr, and owned software resources are released
on both success and error paths.

## Moving-average report

`report_write` visits records in increasing timestamp order through `store.h`.
Readings are numbered starting at 1. The default window W is 30 readings, and
the caller may supply another positive window size. Each average uses exactly
the latest W temperatures, including the current reading; fewer than W readings
produce no output. Output occurs on globally numbered readings 10, 20, 30, ...
only when the window is full. For example, W=9 first prints on reading 10 using
readings 2 through 10. No partial window or extra final line is printed.

Each line has the form `YYYY-MM-DD HH:MM:SS average=21.0000`, followed by a
newline. The timestamp is the latest reading in that window, formatted in UTC;
the temperature average is in degrees Celsius with four decimal places.
A circular buffer and double-precision rolling sum take O(W) memory and O(N)
time for N records. Invalid arguments, allocation failures, nonfinite readings,
UTC conversion failures, and output errors return -1; output may be partial.
The caller retains ownership of the output stream and record store.

## State statistics hash table

The opaque auxiliary table uses exactly three buckets with separate chaining.
The hash is `(unsigned)state % 3`: OFF (0) and LOCKOUT (3) share bucket 0,
HEATING (1) uses bucket 1, and COOLING (2) uses bucket 2. This simple mapping
intentionally exercises collisions while keeping chains short for four states.

Each successful `aux_update` records one one-second tick in the supplied state.
The first reading initializes both temperature extrema; later readings increment
the tick count and update the minimum and maximum. Missing states have no entry.
Invalid states, nonfinite temperatures, allocation failure, and tick-count
overflow return -1 without changing statistics. Lookup exposes read-only,
table-owned entries; visitation order is unspecified. Destruction frees every
node in every chain before freeing the table.

With N entries and B buckets, lookup/update has expected O(1 + N/B) cost and
worst-case O(N) cost; visiting or destroying the table takes O(B + N).
Creation initializes B buckets in O(B). Here N is at most four and B is three.
An alternative is a direct array indexed by state: lookup/update is O(1),
creation and visitation are O(S) for S possible states, and destruction frees
one allocation in O(1). It avoids collisions and node allocations for this small
fixed enum, but separate chaining satisfies the assigned structure and allocates
statistics entries only for observed states.

## Record store

`record_t` contains a `reading_t` (timestamp, temperature, and humidity), the
`fsm_state_t` for that tick, and a `uint32_t` status word. Only the timestamp
participates in `record_compare`; direct comparisons avoid subtraction overflow.

The opaque store owns copies of inserted records. Duplicate timestamps return
1 without replacing the original record; invalid input or allocation failure
returns -1. Successful insertion returns 0. Lookup returns a read-only pointer
valid until store destruction, and callbacks visit records in timestamp order.
Callbacks must not insert records or destroy the store during traversal.

Increasing timestamps would make an ordinary BST a right-child chain, with
linear lookup and insertion costs. The store instead uses AVL rotations and
cached node heights to maintain logarithmic height, lookup, and insertion.
Rotations relink nodes without moving record allocations, preserving lookup
pointers. Count and height queries take constant time; traversal and destruction
take linear time, with logarithmic recursion depth. Empty trees have height zero
and a single-node tree has height one.

## Finite State Machine (FSM)

### Purpose

The thermostat uses a finite state machine to regulate room temperature with hysteresis and compressor lockout protection. The FSM has four states: `FSM_OFF`, `FSM_HEATING`, `FSM_COOLING`, and `FSM_LOCKOUT`.

The state machine separates event detection, transition selection, and action execution. `fsm_determine_event()` evaluates the current temperature, system switch, timestamp, and lockout deadline. `fsm_get_transition()` selects the next state and action using a two-dimensional transition table. `fsm_apply_transition()` executes the action and updates the controller's stored state, LED outputs, and compressor lockout deadline.

### Operating thresholds

| Condition | Threshold |
|---|---|
| Start heating | Temperature below 20.0°C |
| Stop heating | Temperature at or above 21.5°C |
| Start cooling | Temperature above 23.0°C |
| Stop cooling | Temperature at or below 21.5°C |
| Compressor lockout | 120 ticks (120 seconds) |

### Events

| Event | Description |
|---|---|
| `EV_SYSTEM_OFF` | The SYSTEM_ON switch is disabled |
| `EV_NEED_HEAT` | Heating should begin |
| `EV_HEAT_DONE` | The heating stop threshold has been reached |
| `EV_NEED_COOL` | Cooling is needed and compressor restart is permitted |
| `EV_COOL_DONE` | The cooling stop threshold has been reached |
| `EV_COOL_BLOCKED` | Cooling is needed but the compressor is locked out |
| `EV_LOCKOUT_EXPIRED` | The lockout deadline has passed without cooling being needed |
| `EV_HOLD` | The current state should remain unchanged |

### Transition table

The transition table is indexed by current state and event. Each entry contains a next state and an action. The following entries represent all 32 combinations, including safe self-transitions for events that the normal event detector does not generate.

| State | Event | Next state | Action |
|---|---|---|---|
| OFF | SYSTEM_OFF | OFF | ALL_OFF |
| OFF | NEED_HEAT | HEATING | HEAT_ON |
| OFF | HEAT_DONE | OFF | KEEP |
| OFF | NEED_COOL | COOLING | COOL_ON |
| OFF | COOL_DONE | OFF | KEEP |
| OFF | COOL_BLOCKED | LOCKOUT | ALL_OFF |
| OFF | LOCKOUT_EXPIRED | OFF | KEEP |
| OFF | HOLD | OFF | KEEP |
| HEATING | SYSTEM_OFF | OFF | ALL_OFF |
| HEATING | NEED_HEAT | HEATING | KEEP |
| HEATING | HEAT_DONE | OFF | ALL_OFF |
| HEATING | NEED_COOL | COOLING | COOL_ON |
| HEATING | COOL_DONE | HEATING | KEEP |
| HEATING | COOL_BLOCKED | LOCKOUT | ALL_OFF |
| HEATING | LOCKOUT_EXPIRED | HEATING | KEEP |
| HEATING | HOLD | HEATING | KEEP |
| COOLING | SYSTEM_OFF | OFF | STOP_COOL_START_LOCKOUT |
| COOLING | NEED_HEAT | COOLING | KEEP |
| COOLING | HEAT_DONE | COOLING | KEEP |
| COOLING | NEED_COOL | COOLING | KEEP |
| COOLING | COOL_DONE | LOCKOUT | STOP_COOL_START_LOCKOUT |
| COOLING | COOL_BLOCKED | COOLING | KEEP |
| COOLING | LOCKOUT_EXPIRED | COOLING | KEEP |
| COOLING | HOLD | COOLING | KEEP |
| LOCKOUT | SYSTEM_OFF | OFF | ALL_OFF |
| LOCKOUT | NEED_HEAT | HEATING | HEAT_ON |
| LOCKOUT | HEAT_DONE | LOCKOUT | KEEP |
| LOCKOUT | NEED_COOL | COOLING | COOL_ON |
| LOCKOUT | COOL_DONE | LOCKOUT | KEEP |
| LOCKOUT | COOL_BLOCKED | LOCKOUT | KEEP |
| LOCKOUT | LOCKOUT_EXPIRED | OFF | ALL_OFF |
| LOCKOUT | HOLD | LOCKOUT | KEEP |

`STOP_COOL_START_LOCKOUT` turns off both actuators and records `lockout_until = now + 120`. `KEEP` preserves the existing actuator output. Other actions select the desired furnace or compressor output.

### Design decisions

1. The system switch has the highest priority. Disabling the thermostat immediately turns off the furnace and compressor.
2. Compressor lockout starts whenever an operating compressor stops, including when the system is switched off.
3. The compressor lockout deadline remains stored even if the FSM enters OFF or HEATING.
4. Heating is allowed during compressor lockout because the protection applies to the compressor rather than the furnace.
5. A rapid transition from HEATING to COOLING is allowed when cooling is needed and no compressor lockout is active.
6. A rapid drop from COOLING to the heating range stops cooling first. Heating may begin on the following tick.
7. Heating starts strictly below 20.0°C; cooling starts strictly above 23.0°C. Both stop thresholds include equality at 21.5°C.
8. Humidity is measured and recorded but does not control actuator transitions, because the assigned operating rules use temperature thresholds.
9. The FSM event detector belongs in `fsm.c` so that temperature decisions can be tested independently of hardware register access.
10. Invalid transition-table indexes return a safe OFF transition. Normally unreachable state/event combinations are defined as self-transitions.

### Evaluation of the assigned states

The four assigned states provide a clear representation of the thermostat's main operating modes. Separating HEATING and COOLING prevents ambiguity about which actuator should operate, while LOCKOUT makes compressor protection explicit. One limitation is that LOCKOUT describes both a state and a time-dependent restriction. Since the system can enter HEATING or OFF before the compressor lockout expires, the controller must retain the lockout deadline independently of its current state. This design preserves the four required states while preventing premature compressor restarts.

### State diagram

The arrows below show normal classified transitions; HOLD retains the current
state/output, and disabling SYSTEM_ON always reaches OFF. Every compressor stop
sets a new deadline, including a stop caused by SYSTEM_ON becoming zero.

```text
              T < 20                 T >= 21.5, T <= 23
       +---------------> [HEATING] -------------------+
       |                       |                       |
     [OFF] <-------------------+-----------------------+
       |        SYSTEM_ON=0    |
       | T > 23, ready         | T > 23, ready
       v                       v
    [COOLING] -- T <= 21.5 --> [LOCKOUT]
       ^                          |   |
       | T > 23, now >= deadline  |   +-- T < 20 --> [HEATING]
       +--------------------------+
                                  +-- expired, T >= 20, T <= 23 --> [OFF]

[OFF] or [HEATING] -- T > 23, now < deadline --> [LOCKOUT]
[COOLING] -- SYSTEM_ON=0, start deadline --> [OFF]
[LOCKOUT] or [HEATING] -- SYSTEM_ON=0, preserve deadline --> [OFF]
```

### Input-policy details

SYSTEM_ON is a level input, not a press event. Turning it off in HEATING,
COOLING, or LOCKOUT changes the next recorded state to OFF immediately. Thus
turning it back on is necessarily observed from OFF, rather than from an active
state. `unexpected_input.txt` tests falling edges from all four states (including
OFF) and rising edges after shutdown, then hot/cold jumps during protection.
Switch bits above bit 0 are ignored by the one-switch hardware configuration.
Humidity has no control thresholds; 0 and 100 percent are included as boundary
inputs in the threshold scenario. Finite out-of-range physical readings follow
iom361's clamping behavior, then sensor rounding; they are not interpreted as
additional emergency events. EOF ends replay without appending a synthetic tick
or shutdown record. There is no automatic temperature feedback from actuators.

## Time representation and the 2038 boundary

If `time_t` were a signed 32-bit integer storing Unix seconds, its last positive
instant would be 2038-01-19 03:14:07 UTC. Signed arithmetic past that limit is
undefined behavior; on systems that wrap it may appear to jump into December
1901, corrupting timestamp ordering and deadline comparisons. The project
checks unsigned arithmetic and round-trip representability before replaying a
tick, and reserves 120 seconds for a possible compressor deadline. Therefore
it rejects a start/tick later than 2038-01-19 03:12:07 UTC on such a platform
rather than executing an overflowing transition. A signed 64-bit `time_t` removes
this particular 2038 limitation. UTC formatting uses `gmtime`/`strftime` from the
shared `clock` module; no local-time conversion or wall-clock sleep is used.

## Required scenarios and test oracles

Expected files contain exact stdout, without explanatory comments. Their names
match the input stem with `.expected.txt` appended. Input files contain comments
explaining their purpose. The shell regression suite runs the application and
compares all bytes; report is the only fixture run with `--report`.

| Input | Expected result / evidence |
|---|---|
| `normal_operation.txt` | Heat from 19.5 C until 21.5; cool from 23.5 until 21.5; respect deadline and restart. |
| `every_state.txt` | Each state entered at least twice; 246 ticks total. OFF=5, HEATING=3, COOLING=2, LOCKOUT=236. |
| `thresholds.txt` | Exact 20, 21.5, 23 C boundaries, neighboring tenths, deadline equality, and humidity extremes. |
| `system_off.txt` | Immediate heat/cool shutdown and reenable without bypassing a stored lockout. |
| `unexpected_input.txt` | SYSTEM_ON edges in every state, heat-to-hot jump, and cool-to-cold jump. |
| `report.txt` | Fifty readings; first line at tick 29, then 39 and 49 with means 21, 24, 27 C. |
| `midnight.txt` | Starts at 2026-10-06 23:59:40 UTC, ends 2026-10-07 00:00:10. |

The expected traces were constructed from explicit state intervals and direct
status-bit arithmetic, independently of the executable. The report uses ten
readings at each of 18, 21, 24, 27, and 30 C: each 30-reading average spans three
plateaus, giving (18+21+24)/3=21, (21+24+27)/3=24, and (24+27+30)/3=27.
The expected-state replay test independently applies production FSM actions and
hash updates and checks their hand-counted totals and extrema. State statistics
are not printed in the trace or report, so the C test inspects them explicitly.

## Build and verification

`make` builds `thermostat`; `make test` runs eleven C test executables and two
shell suites and finishes with a passed/failed **test-program** total, not an
individual assertion count. It covers every required module, clock boundaries,
status round trips, parser errors, and seven scenario/output comparisons.
`make clean` removes the artifact directories and application produced by this
Makefile. C11 builds enable `-Wall -Wextra -Werror`; HW1 helpers are compiled from
`../hw01/bits.c` within this same repository. Instructor iom361 files are unchanged.

`make sanitize` rebuilds the application and tests in `.build-sanitize` using
AddressSanitizer and UndefinedBehaviorSanitizer. LeakSanitizer cannot run in the
traced agent environment: its runtime reports that ptrace is unsupported.
`ASAN_OPTIONS=detect_leaks=0 make sanitize` checks address/undefined behavior here;
run unmodified `make sanitize` outside this environment for leak verification.
Neither the workaround nor passing address tests is a claim that leak checking
ran successfully. Allocations and cleanup are also exercised by empty, nonempty,
collision-chain, malformed-input, and successful replay paths.
