# Drag Strip Serial Protocol

Each message is one printable ASCII line terminated by `LF`. Bytes outside
ASCII `0x20` through `0x7E` are not permitted inside a message.

The serial link runs at 115200 baud.

Current source firmware is Mega DragMC 0.6.15 / Due 0.1.8, protocol 13. Protocol 9 added optional
starter-button authorization. Protocol 10 captures speed-trap and finish on the
first sampled raw blocked edge and adds requested scan-timing diagnostics. Pins,
staging debounce, and Tree timing are unchanged.
Protocol 11 adds lane-scoped monitoring and `CAPTURE` sensor status. The Due
physically detaches unused inputs; the Mega retains polling and filters diagnostics.

Protocol 12 introduced acknowledged setup. Protocol 13 adds compact replies
and versioned arming. **Update DragWin first.** It accepts hardware setup only
for recognized Mega/Due identities using 12 or 13. With 13, DragWin sends
`SETUP:BEGIN:13`, waits for `ACK:SETUP:BEGIN:13`, then sends each setting and
waits for the matching `ACK:SET:...` before sending `ARM:AUTO:13` or
`ARM:MANUAL:13`. The ARM acknowledgement also echoes the suffix. With 12,
omit the final `:13` on these commands and replies. Protocol 13 boards reject
untagged setup/arm requests with `ERROR:SETUP:REQUIRES_PROTOCOL_13` rather
than starting a race an old client cannot interpret. Setup holds the
Tree until ARM succeeds. A live race, staging hold, or pending final results
rejects setup and arming. If setup is interrupted, correct the error and
retry setup from the beginning; the hold lasts until ARM, explicit RESET, or
controller reboot. `SETUP:CANCEL` acknowledges cancellation while keeping the
controller disarmed; a fresh setup and ARM or an explicit RESET releases the
hold. RESET intentionally abandons the current controller race.

A finish or downstream timing edge is eligible only after a qualified launch.
DragWin does not resume a partial result stream across a disconnect: a lost
frame, connection change, or incomplete final result interrupts the run.
Tournament results must pass validation before advancement can be confirmed.

```text
PART:PART:PART:XX
```

`XX` is the two-digit uppercase hexadecimal XOR of every ASCII byte before the
final checksum colon. The checksum excludes that colon and the line ending.

```text
PING:10
ACK:PING:63
```

## Protocol 13 wire format

DragWin records the actual wire line in the RAW log. After checksum validation
it expands compact messages into the long field names in the reference below.
The baud rate, units, physical lane numbers, XOR and LF framing are unchanged.
Commands other than setup/arm and their ACKs keep the existing spellings.
Unknown commands receive `ERROR:COMMAND:UNKNOWN`, not an echo of arbitrary input.

Examples with checksums (append LF):

```text
EV:L1:A1:S:1234:T:1234567:2D
RES:L1:ET:958800:S:1234:T:1234567:2D
SN:1:SPEED_TRAP:IN:1:CAP:1:BLK:0:RAW:0:E:1000:US:1136:30
```

- HELLO keeps product, firmware, PROTO, MCU and LANES; `HEAT` replaces `HEAT_LANES`.
- `HB:<ms>:S:<seq>:STATE:<state>:TOKEN:<token>` is the heartbeat.
- `EV` and `RES` mean EVENT and RESULT. Every one ends with
  `:S:<sequence>:T:<controller-ms>` before the checksum. TREE event names
  are unchanged. `L1` through `L4` replace `LANE:1` through `LANE:4`, also in
  `RES:PLACE:<place>:L4` and `RES:WINNER:L4`. `RES:NO_WINNER` has no lane.
- `A1/A2/A3` are individual amber events. `RT` is signed reaction time.
  `ET`, `BO`, `I1`, `I2`, `TRAP` are elapsed, breakout, interval 1/2 and
  speed-trap times, all in microseconds. `MPH100` is hundredths of MPH.
  `ET_NA`, `I1_NA`, `I2_NA`, `MPH_NA` indicate unavailable values;
  `MPH_INVALID` means invalid speed. Other lane names such as FOUL and
  VALID are unchanged.
- `SN:<lane>:<sensor>:IN:<installed>:CAP:<capture>:BLK:<blocked>:RAW:<raw>:E:<edges>:US:<pulse-us|NONE>`.
- `ST:TREE:<state>:<race-mode>:<lane-count>:<heat-list>:<track-in-x1000>:<trap-in-x1000>`.
- `ST:SETTINGS:TREE:<tree>:DELAY:<ms>:STAGING:<mode>`.
- `ST:L1:DIAL:<ms>:PRE:<prestage>:LATCH:<latched>:STG:<stage>:TRAP:<trap>:FIN:<finish>:FOUL:<foul>:DONE:<finished>`.
  Other STATUS lines retain their full names.

### Buffer audit

The controller uses 24 fixed 72-byte transmit slots. Each allows 67 payload
characters including metadata, three checksum characters, LF and a terminating
NUL (not sent). Worst cases include 65 for the current Due HELLO, 66 for heartbeat,
65 for tree status and sensor diagnostics. Queue insertion rejects overflow
before publication. The 96-byte receive buffer allows 95 printable command
characters including checksum. LF or CRLF terminates input. Overlong or
nonprintable input is discarded through LF; bad checksums are rejected before
dispatch. Do not pad fields or insert empty fields. XOR detects some, not all,
corruption; it is not authentication.

The three examples above take 29, 37 and 57 wire bytes versus 44, 55 and
86 in protocol 12. These are encoded lengths, not measured scan-time gains.
Before track deployment repeat the pulse-generator comparison with monitoring
on and off, check sequence gaps, and run a two-lane handicap heat with both
interval pairs, manual start, red light and a deliberate disconnect.

## Race modes

- `HEADS_UP`: all four lane trees run together. Legal finishers are ranked by
  finish-line crossing order.
- `BRACKET`: each lane has a dial-in. The slowest dial starts its tree first;
  every other lane is delayed by `slowest dial - lane dial`. A legal
  non-breakout finisher beats a breakout. If every eligible finisher breaks
  out, the smallest breakout wins. A foul lane is never eligible.

Dial-ins use integer milliseconds on the wire. The controller accepts
`100` through `60000`.

The active lane count is either `2` or `4`. Plain `SET:LANES:2` selects 1 and 4.
Starting with Mega 0.6.15 / Due 0.1.8, `SET:LANES:2:2,3` selects the middle pair.
Use two distinct ascending digits 1 through 4 separated by a comma. ACK echoes
the full command. This sets the default heat mask; HEAT_LANES may narrow it
without moving the physical lanes. STATUS lane count alone cannot identify a pair.

Track and speed-trap lengths use integer thousandths of an inch. They are
updated together, and the speed-trap length must be shorter than the track.
Track length is race metadata; speed-trap length is used for MPH calculation.

Sensor status fields use logical blocked state, not raw voltage. With the
current active-HIGH LM393 sensors, `1` means the beam is blocked and `0` means
the beam is clear.

Each lane may optionally enable two interval timers between stage and the speed
trap. Their pins are always initialized, but disabled interval timers are
ignored by race and track-clear logic. Interval times are cumulative from the
stage beam clearing at launch.

## Tree modes

- `FULL`: amber 1, amber 2, amber 3, and green are separated by 500 ms.
- `PRO`: all three ambers illuminate together, followed by green after 400 ms.

The staged delay is independent of Tree cadence. In Automatic mode it controls
the wait from all participating lanes being fully staged to the first amber and accepts `0`
through `5000` milliseconds. The default is `500` ms. If any participating car
leaves the stage beam during this delay, the start is aborted and staging
begins again without assigning a red light.

### Starter Button Mode

`SET:START_MODE:MANUAL` selects starter authorization; `AUTO` is the power-up
default. Mode changes are rejected during an active race or result delivery.
`ARM:MANUAL:13` and `ARM:AUTO:13` choose the mode and arm exactly one pass.

Mega 0.6.14 and Due 0.1.7 support optional `ARM:MANUAL:13:HUB75`, `ARM:AUTO:13:HUB75` and
`LIGHT_TEST:START:HUB75`. ACK echoes the entire request. The suffix requests
a one-way mirror of conventional lights for this pass or test only. A panel ARM
outside the display pair returns `ERROR:SETUP:HUB75_LANES`. The pair is 1 and 4
in four-lane mode. For a custom pair, ARM uses the configured layout; lamp test
uses e.g. `LIGHT_TEST:START:HUB75:2,3` independently of race setup.
Unmodified commands select conventional only. DragWin checks controller identity,
version and lanes before sending these extensions. Acknowledgement is from
DragMC, not the panel. See [panel link](../DragTreePanel/README.md).
Only waiting for lanes, showing results after delivery, or waiting for clear
accept setup or ARM. Otherwise expect `ERROR:STATE:SETUP` or `ERROR:STATE:ARM`.
On Mega 0.6.12 and Due 0.1.4, boot, RESET and completion leave racing disarmed.
RESET preserves the selected mode but does not authorize another start.
A staging abort permits restaging within the same arm, with a new manual token.
`WAITING_FOR_ALL_LANES` alone is not an ARM acknowledgement. Older protocol
12 boards do not guarantee one-pass arming; update both targets before testing.

In manual mode all participating lanes must stage before
`EVENT:TREE:WAITING_FOR_START:<token>` is emitted. The operator sends
`START_TREE:<token>`. The controller accepts it only in the staged state, with
all required beams still satisfied, no light test, and no prior authorization.
It replies `ACK:START_TREE` and `EVENT:TREE:START_AUTHORIZED`, then runs the
configured staged delay starting at acceptance, followed by the normal Tree.
An early, duplicate, stale-token, or otherwise invalid request produces
`ERROR:STATE:START_TREE`; it never starts or restarts the delay.

Rollout during the wait or delay aborts staging and cancels authorization.
Restaging creates a different nonzero 16-bit token and requires a fresh click.
The token is an attempt identifier, not authentication. It wraps after 65,535
staging attempts. Each heartbeat now includes `START_TOKEN:<token>`; state is
`WAITING_FOR_START` before authorization or `START_DELAY` afterward. This lets
Windows recover readiness if the initial staged event was missed. Status adds
`STATUS:START_MODE:<AUTO|MANUAL>:START_TOKEN:<token>:AUTHORIZED:<0|1>`.

Windows enables Start Tree only for an armed manual run, a compatible identified
Mega (protocol 9+), fresh heartbeat, and a current staged token. It disables
after clicking, on rollout, race start/completion, reboot, or disconnect.
Demo simulation remains independent of the physical starter control.

Staging detection defaults to `BOTH_BLOCKED`, which requires the pre-stage and
stage beams to be blocked at the same time. `IN_ORDER` is intended for manual
testing: it latches a pre-stage blockage while the stage beam is clear, then
accepts a later stage blockage even after the pre-stage beam has cleared.

## Windows-to-controller commands

- `SETUP:BEGIN:13`, `SETUP:CANCEL`, `ARM:AUTO:13`, `ARM:MANUAL:13` (see version rules above)
- `PING`
- `IDENTIFY`
- `STATUS`
- `SENSOR_DIAGNOSTICS`
- `SENSOR_MONITOR:START`
- `SENSOR_MONITOR:START:<lane-list|NONE>` (protocol 11; for example `1` or `1,4`)
- `SENSOR_MONITOR:STOP`
- `LIGHT_TEST:START`
- `LIGHT_TEST:SET:<lane>:<PRESTAGE|STAGE|AMBER_1|AMBER_2|AMBER_3|GREEN|RED>:<0|1>`
- `LIGHT_TEST:OFF`
- `LIGHT_TEST:STOP`
- `RESET_SENSOR_DIAGNOSTICS`
- `RESET`
- `SET:LANES:<2|4>`
- `SET:LANES:2:<left>,<right>`
- `SET:HEAT_LANES:<comma-separated-physical-lanes>`
- `SET:INTERVAL_LANES:<NONE|comma-separated-physical-lanes>`
- `SET:DISTANCES:<track-inches-x1000>:<trap-inches-x1000>`
- `SET:MODE:HEADS_UP`
- `SET:MODE:BRACKET`
- `SET:TREE:FULL`
- `SET:TREE:PRO`
- `SET:STAGED_DELAY:<0-5000-milliseconds>`
- `SET:STAGING_MODE:<BOTH_BLOCKED|IN_ORDER>`
- `SET:DIAL:<lane>:<milliseconds>`

Race, Tree, staging-mode, lane, distance, staged-delay, and dial changes are
accepted only outside staging and an active race.

## Controller-to-Windows messages (expanded names)

- `HELLO:DRAG_MC:<firmware-version>:PROTO:<protocol-version>:MCU:MEGA2560:LANES:<2|4>:HEAT_LANES:<list>`
- Experimental Due race target uses the same commands and results with
  `HELLO:DRAG_MC_DUE:0.1.7:PROTO:13:MCU:SAM3X8E:LANES:<2|4>:HEAT_LANES:<list>`
  for the current source; older Due 0.1.2 uses protocol 11.
  It is not a Mega firmware-update target; see `DUE_PORT.md`. Due intervals,
  trap and finish use ISR raw-edge timestamps, while stage/pre-stage retain
  2 ms qualification. Due scan diagnostics measure main-loop snapshots, not
  interrupt latency. The older `DRAG_MC_DUE_LIGHT_TEST` remains light-only.
  Due 0.1.1 reports `ERROR:SENSOR_CAPTURE_NOISE:LANE:<n>:SENSOR:<name>` and
  disables a pin after 32 ISR callbacks without a main-loop snapshot. Capture
  stays disabled until `RESET_SENSOR_DIAGNOSTICS` or reboot. Fix/bias the input
  before reset; a required sensor fault prevents that lane's race capture.
  Due 0.1.6 rejects ARM with this same error instead of ACK if an installed
  input in the selected heat is still quarantined. Check wiring, use Sensor
  Test > Reset Counts, verify capture and re-arm. Inactive lanes are ignored.
- `HEARTBEAT:<controller-millis>:SEQ:<last-event-sequence>:STATE:<state>`
- Mega 0.6.9 emits `EVENT:TREE:HEARTBEAT_QUIET` when it begins deferring
  heartbeats during an automatic staged hold or after a manual start is
  authorized, through active racing. It resumes with an immediate heartbeat
  on leaving that window, including abort or completion. The Due target is
  unchanged. A quiet event is not proof of continued connection; applications
  must retain stale/disconnected safeguards and treat lost quiet events safely.
- `ACK:PING`
- `ACK:RESET`
- `ACK:SENSOR_MONITOR:START`
- `ACK:SENSOR_MONITOR:STOP`
- `ACK:LIGHT_TEST:START`
- `ACK:LIGHT_TEST:SET:<lane>:<light>:<0|1>`
- `ACK:LIGHT_TEST:OFF`
- `ACK:LIGHT_TEST:STOP`
- `ACK:RESET_SENSOR_DIAGNOSTICS`
- `ACK:SET:LANES:<2|4>`
- `ACK:SET:LANES:2:<left>,<right>`
- `ACK:SET:HEAT_LANES:<comma-separated-physical-lanes>`
- `ACK:SET:INTERVAL_LANES:<NONE|comma-separated-physical-lanes>`
- `ACK:SET:DISTANCES:<track-inches-x1000>:<trap-inches-x1000>`
- `ACK:SET:MODE:<mode>`
- `ACK:SET:TREE:<FULL|PRO>`
- `ACK:SET:STAGED_DELAY:<milliseconds>`
- `ACK:SET:STAGING_MODE:<BOTH_BLOCKED|IN_ORDER>`
- `ACK:SET:DIAL:<lane>:<milliseconds>`
- `STATUS:TREE:<state>:MODE:<mode>:LANES:<2|4>:HEAT_LANES:<list>:TRACK_IN_X1000:<value>:TRAP_IN_X1000:<value>`
- `STATUS:SETTINGS:TREE:<FULL|PRO>:STAGED_DELAY_MS:<milliseconds>:STAGING_MODE:<BOTH_BLOCKED|IN_ORDER>`
- `STATUS:INTERVAL_LANES:<NONE|comma-separated-physical-lanes>`
- `STATUS:INTERVALS:LANE:<lane>:ENABLED:<0|1>:INTERVAL_1:<0|1>:INTERVAL_2:<0|1>`
- `STATUS:LANE:<lane>:DIAL_MS:<milliseconds>:PRESTAGE:<0|1>:PRESTAGE_LATCHED:<0|1>:STAGE:<0|1>:SPEED_TRAP:<0|1>:FINISH:<0|1>:FOUL:<0|1>:FINISHED:<0|1>`
- `SENSOR:<lane>:<name>:INSTALLED:<0|1>:CAPTURE:<0|1>:BLOCKED:<0|1>:RAW:<0|1>:EDGES:<count>:PULSE_US:<microseconds|NONE>`
  (`CAPTURE` added in protocol 11; older firmware omits it.)
- `EVENT:TREE:<state>`
- `EVENT:TREE:STAGING_ABORTED`
- `EVENT:LANE:<lane>:AMBER_<1|2|3>`
- `EVENT:LANE:<lane>:PRO_AMBERS`
- `EVENT:LANE:<lane>:GREEN`
- `EVENT:LANE:<lane>:FOUL`
- `EVENT:LANE:<lane>:REACTION_US:<microseconds>`
- `EVENT:LANE:<lane>:SPEED_TRAP`
- `RESULT:LANE:<lane>:INTERVAL_1_US:<microseconds>`
- `RESULT:LANE:<lane>:INTERVAL_2_US:<microseconds>`
- `RESULT:LANE:<lane>:INTERVAL_1_UNAVAILABLE`
- `RESULT:LANE:<lane>:INTERVAL_2_UNAVAILABLE`
- `RESULT:LANE:<lane>:SPEED_TRAP_US:<microseconds>`
- `RESULT:LANE:<lane>:ELAPSED_US:<microseconds>`
- `RESULT:LANE:<lane>:VALID`
- `RESULT:LANE:<lane>:BREAKOUT_US:<microseconds>`
- `RESULT:LANE:<lane>:SPEED_MPH_X100:<hundredths-of-mph>`
- `RESULT:LANE:<lane>:DNF`
- `RESULT:PLACE:<place>:LANE:<lane>`
- `RESULT:WINNER:LANE:<lane>`
- `RESULT:NO_WINNER`
- `ERROR:CHECKSUM`
- `ERROR:COMMAND:<command>`
- `ERROR:STATE:RACE_ACTIVE`
- `ERROR:STATE:LIGHT_TEST_INACTIVE`
- `ERROR:VALUE:<setting>`

`EVENT` and `RESULT` frames include trailing metadata:

```text
:SEQ:<sequence>:MS:<controller-millis>
```

The sequence number increments for each `EVENT` or `RESULT` frame and resets
when the controller resets. Windows should treat these fields as metadata; the
race meaning is still in the leading fields.

Sensor diagnostics use raw transitions. Only pre-stage and stage retain 2 ms
qualification. Mega uses the first sampled blocked edge for trap and finish
since 0.6.7 and both intervals since 0.6.12. Pulses entirely between scans can
still be missed. Due uses interrupt timestamps for all four downstream inputs.
The first qualifying crossing latches; a noise spike can arrive before the car.
`EDGES` counts clear-to-blocked transitions.
`PULSE_US` is the duration of the most recently completed blocked pulse, or
`NONE` if no pulse has completed since startup or the last diagnostic reset.
Counters saturate rather than wrapping and can be cleared without resetting
the race controller.

Protocol 10 adds `SCAN_DIAGNOSTICS`, which replies once with
`STATUS:SCAN:MAX_GAP_US:<microseconds>:MAX_DURATION_US:<microseconds>`.
These are the largest intervals between starts of full 24-input scans and the
largest scan execution time since startup or `RESET_SENSOR_DIAGNOSTICS`.
They are not per-pin measurements; gap plus duration is a conservative bound
on spacing between two samples of an individual input in the observed window.
Observed maxima are not a guarantee against future longer delays.
Use Sensor Test > Read Scan Timing after a pass. Nothing is automatically
streamed for this measurement, and the values persist after a race completes.

Protocol 6 adds leased sensor monitoring. `SENSOR_MONITOR:START` sends an
initial snapshot incrementally and then sends change-only `SENSOR` frames. The
same command renews the three-second lease without repeating the snapshot.
`SENSOR_MONITOR:STOP`, lease expiration, or a controller reset stops the
stream. Diagnostic frames retain four free output-queue positions for
race-critical traffic, and a pending sensor remains pending until its newest
state is successfully queued. DragWin renews the lease once per second.

Protocol 11 adds `SENSOR_MONITOR:START:<lane-list|NONE>`. The list accepts unique
physical lane numbers 1-4, independently of race lane count; NONE selects no
lanes. Malformed/duplicate lists return `ERROR:VALUE:SENSOR_MONITOR` without
changing scope. Identical renewals retain the current capture baseline and do
not repeat snapshots. A changed list replaces pending diagnostics and snapshots
the new scope. Required sensors and configured installed intervals are captured;
uninstalled interval positions are reported as not installed, not enabled for ISR
capture. The unscoped legacy START selects all lanes' installed sensors.

On Due 0.1.4, idle startup has all sensor interrupts detached. ARM
enables only participating/installed inputs, taking a fresh baseline
without counting an edge. An armed race overrides diagnostic scope. Once the
race finishes, the active monitor lease resumes, or all sensor interrupts are
detached if there is no monitor. STOP/lease expiry cannot disable race inputs.
Disabled inputs discard pending edges but retain diagnostic counters; noise
faults require explicit diagnostic reset after correcting wiring. `CAPTURE:0`
also covers noise-quarantined inputs. Mega 0.6.8 filters diagnostic traffic by
scope but continues polling all inputs.

Protocol 8 adds guarded tree-light testing. `LIGHT_TEST:START` is accepted only
while the controller is waiting for staging and temporarily suspends normal
staging and race-tree updates. `SET` controls one of the seven outputs for a
physical lane, while `OFF` clears all 28 tree outputs without leaving test
mode. Lights retain their commanded state until another `SET`, `OFF`, `STOP`,
or `RESET` command is received. `STOP` and `RESET` clear all outputs and return
the controller to normal staging behavior. If serial communication is lost,
the selected lights remain on; reconnect and send `STOP` or `RESET`, or power
cycle the controller, to clear them.

`BLOCKED` is the debounced state used by race logic; `RAW` is the immediate
electrical state. `INSTALLED` is `0` only for optional interval positions that
are disabled. `SENSOR_DIAGNOSTICS` remains available as a compatibility
snapshot, but its frames are also emitted incrementally rather than filling
the serial queue in one command.

An enabled interval timer sends its cumulative launch-relative time when its
beam is blocked. If the finish is reached without that interval, the controller
sends the corresponding `UNAVAILABLE` result. Missing or disabled interval
timers never prevent a pass from finishing. Segment times are calculated by
Windows from adjacent cumulative values.

Firmware 0.6.5 queues completed-lane results incrementally and retries when the
output queue is full. Final lane data, placements, and the bracket winner are
queued before `EVENT:TREE:RACE_COMPLETE`; the result hold begins only after
that completion frame is queued. Diagnostics pause during final result delivery.
Reaction, foul, and available interval data may be repeated in the final lane
snapshot so a previously dropped live frame does not leave the result incomplete.

`IDENTIFY` makes the controller resend its `HELLO` frame. DragWin uses this
after a firmware upload so verification does not depend on catching the one
startup transmission while the serial port is reopening.

`REACTION_US` is sent for both legal and foul starts; a negative value is the
amount by which the lane left before green. It precedes the lane's `FOUL`
event. At race completion, the controller sends authoritative `PLACE` messages.
In bracket mode, legal finishers rank first by stripe crossing, breakouts rank
next by least breakout, and red lights rank next by smallest negative-reaction
magnitude. DNFs are not assigned a place.
