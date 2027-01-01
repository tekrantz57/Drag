# Project Status

Drag is an experimental slot-car drag timing and tournament-control project.
Its software workflows are substantially implemented, while full physical-track
validation remains in progress.

The current packaged beta milestone is `v0.10.0-beta.2`. DragWin displays the
exact Git tag for tagged builds and includes commit and dirty-state details for
development builds.

Self-contained Windows x64 and ARM64 ZIPs include a no-controller demo launcher.
See `TRY_DEMO.md`; four-lane physical validation is still pending.

## Current Source

- DragMC Mega 0.6.15 and experimental Due 0.1.8 use printable
  [protocol 13](SERIAL_PROTOCOL.md#protocol-13-wire-format). Update DragWin
  first; it supports protocols 12 and 13 for practice and tournament arming.
  Setup is acknowledged and held until ARM; incomplete or interrupted results
  cannot be confirmed for tournament advancement. Finish and downstream timing
  require a qualified launch, with pulses during qualification retained.
  Host regressions and firmware builds pass; controller-to-DragWin end-to-end
  testing of these changes remains outstanding. These are not in beta.2.
- One explicit ARM authorizes one pass on both targets. Boot, RESET and
  completion leave racing disarmed. A staging abort allows another attempt
  within that pass. Both Mega intervals now use the first sampled blocked
  edge, like trap and finish; the Due retains interrupt capture. Pre-stage
  and stage still require qualification. See the [track checks](COMMISSIONING_CHECKLIST.md).
- Tournament DNFs no longer fill vacant advancement spots. If too few cars
  qualify, the operator must rerun the heat. See [tournament rules](TOURNAMENTS.md).
- GitHub source validation now includes both HUB75 panel configurations
  using host simulations, not physical panels. See the [review backlog](../TODO.md#review-priorities).
- Due 0.1.6 rejects arming if a required sensor is still disabled by noise.
  DragWin identifies the lane and sensor and directs the operator to Reset Counts.
  Both starter buttons now have a muted disabled state. Practice shows the
  selected lanes' session dial-ins together without modifying saved defaults.
- [One-panel Due bench results](../DragTreePanel/README.md#bench-record-2026-12-20):
  independent bracket starts, foul isolation and disconnect recovery worked
  with the opt-in 0.1.5 bench build. DragWin's Conventional + HUB75 option
  worked in Light Tree Test on Due 0.1.7. Mega 0.6.14 adds the same option
  for lanes 1 and 4 with a required 5 V to 3.3 V level shift. Mega operation,
  DragTreePanel 0.1.0 mode persistence, dual panels, optical latency and live
  racing still need physical verification. Conventional remains the default.

## Completed

- Experimental Due target in the shared `dragMC` sketch: up to 24 CHANGE-interrupt
  sensor inputs with ISR timestamps/counters, common race/Tree/protocol code,
  preserved Tree pins, and lane 4 sensor remapping to D50-D53. Separate identity
  `DRAG_MC_DUE` keeps the Mega updater blocked. Current Windows source recognizes
  this full Due target for manual starter operation, not the light-only sketch.
  See `DUE_PORT.md`. Not included in beta.2; full bench qualification remains pending.
  October 20: Due 0.1.1 communication and one real LM393 input were reported
  working at 3.3 V (0.09 V clear, 2.98 V blocked). Moving-car timing is unqualified.
  Due 0.1.2 / Mega 0.6.8 add protocol 11 diagnostic lane selection; Due sensor
  interrupts are off at idle and restricted to race participants/installed
  sensors when armed. Sensor Test has an independent saved lane scope, with
  race priority and lease expiry. Scope changes discard pending crossings.
  An Elegoo Mega clone also arrived October 20, reported on COM26 with firmware
  uploaded; complete clone sensor/Tree and timing qualification is still pending.
  Due Programming USB is COM21 on this bench; COM24 was Native USB.
  Current source adds a Due Programming-port updater with separate validated
  BIN package, pinned official bossac acquisition, reset/write/verify/reboot,
  exact identity checks, and explicit board selection for unknown sketches.
  Host safety/failure tests pass. October 20: the operator successfully flashed
  both the Due and Elegoo Mega through DragWin on native Windows. Due/bossac
  Wine testing and deliberate hardware failure/recovery checks remain pending.
  Existing Mega package selection and avrdude remain supported.

- Practice Pass Results shares bracket dial-ins with the main window. Select
  lanes on the main window, then use **Arm Next Pass** in the results window
  and **Start Tree** when manually staged. Editing is locked during the pass.
  Session dials do not overwrite saved defaults or completed results. The
  previous finish stays available through Last Pass until arming succeeds
  or results are cleared. **Next Demo Pass** never arms hardware.
- Current source adds a large completed-pass display for practice and tournament
  heats, with physical lane order, racer/car identities when known, explicit
  outcomes and advancement, optional interval times, and simulation labels.
  It opens automatically and can be reopened with practice's Last Pass button
  or the tournament View > Last Heat Results menu. It remains until closed or
  the next pass is armed (discarding/clearing results also closes it).
  Two-lane finish lead accounts for bracket head starts and is independent of
  the winning decision; it is omitted for missing measurements, DNFs, byes,
  and four-lane heats. Displayed times use four decimals, not a claim of
  validated 0.1 ms accuracy. Existing tables/reports and race rules are unchanged.
  This display is not included in beta.2 downloads.

- The firmware 0.6.7 / protocol 10 change removes speed-trap and finish
  qualification delay, latches the first sampled raw edge, and records requested
  scan-gap/duration diagnostics. Short-pulse, chatter, and unchanged-staging
  host tests pass. Subsequent venue passes were reported after correcting the
  finish wiring, but at-speed capture remains unqualified. Not in beta.2.

- Current source adds optional, saved Starter Button mode for practice and
  tournament heats, with controller-enforced staging, staged delay, and stale-click
  rejection. The feature originated in protocol 9; current hardware arming
  requires protocol 12 or 13 as described above. Not included in beta.2 downloads.
  Host state-machine and Windows regression tests pass. October 21: the operator
  reported that both practice-window and tournament starter buttons work as
  intended. This validates those workflows, not at-speed sensor capture.

- Four lanes or any two physical lanes. Middle-pair hardware validation is pending.
- Heads-up and bracket logic, Full and Pro Trees, staging modes, staged delay,
  dial-ins, reaction times, breakouts, placements, fouls, and DNFs.
- Practice passes, tournaments, lane choice, byes, history, reports, exports,
  backups, restore, diagnostics, and optional SAPI, Piper, or eSpeak NG voice
  announcements.
- Help menu with documentation, beta bug reports, and copyable version information.
- Per-result simulation labels in history and exports, landscape report printing,
  and a four-lane commissioning worksheet.
- Four required and two optional sensor positions per lane throughout firmware,
  protocol, diagnostics, results, persistence, and reports.
- Firmware-maintained raw edge counts and blocked-pulse durations.
- Lane 1 wiring for pre-stage, stage, speed trap, and finish.
- Sensor Test validation of all four lane 1 inputs.
- Multiple complete lane 1 passes using cardboard to interrupt the beams.
- Lane 1 pegboard Tree validation of all seven outputs, D22 through D28, using
  individual light controls and the automatic diagnostic sequence.
- Arduino Due light-tree diagnostic sketch preserving the Mega D22-D49 Tree
  mapping, with a distinct identity that the Mega firmware updater rejects.
- One-lane physical practice-start validation using A0 pre-stage and A1 stage,
  including the normal Tree sequence, a legal green launch, and an early-stage
  release producing a red-light foul.
- In-app Mega firmware download tooling, upload, reconnect, and identity check.
- Self-contained x64 operation under Wine 11 on Intel Linux.
- Native Windows ARM64 operation under ARM64 Wine 11 on a Rock 5B.
- Successful controller firmware updates from both tested Wine environments.
- Persistent Piper and native Linux eSpeak NG helper support, using
  loopback-only services and a speech engine selected in Race Settings.

## Physical Limitation

The 3/4-inch deck initially left the optical path below the guide flag. As of
October 19 tests found missed pulses and insufficient guide-flag clearance at
some sensor positions; A2/A3 were restored to their normal wiring. Later tests
revealed a misconnected finish wire. After correction, the operator reported
ten passes with one legitimate red light and nine clean passes, followed by a
faster-car pass. Some light-colored guide flags required black marker to trigger
the sensors. These observations do not establish accuracy or maximum speed.
On November 28 the venue owner rewired six sensors for one lane. The operator
subsequently reported a successful track test using all six sensors, with
plausible times. This predates protocol 13 and does not qualify two-lane racing.
The next venue milestone is a two-lane bracket heat independent of Trackmate.

## Still Pending

- Repeat six-sensor moving-car tests with protocol 13, recording pulse widths,
  interval consistency and guide-flag colors.
- End-to-end protocol 13 practice and tournament arming, interruption, recovery,
  and result validation with actual controllers.
- Complete the second lane and verify both interval pairs. Two-lane mode uses
  controller lanes 1 and 4. Test independent handicaps and simultaneous finishes
  before expanding to four lanes.
- Final speed-trap distance measurement and speed verification.
- Additional official Mega and compatible-clone updater coverage where hardware
  is available; native Windows Due and Elegoo Mega success is recorded above.
- Firmware-update cancellation and deliberate failure-path testing.
- Venue decisions documented in `TODO.md`, including staging timeout and DNF
  advancement behavior.
- Production tournament operation and feedback from additional operators.
- Live Piper and eSpeak NG validation with DragWin under Wine. The equivalent
  YATSS helper protocol and Piper model caching have been verified on ARM64
  Wine 11.

Mega 0.6.15 uses 3,962 bytes of static SRAM (48%), leaving 4,230 for runtime.
The Serial1 mirror adds 190 bytes versus 0.6.13. For comparison, 0.6.13 used 3,768 bytes of static SRAM (46% of 8,192), leaving 4,424
bytes for runtime use. Rebuilding 0.6.12 with the same tools used 6,857 bytes,
leaving 1,335. Of the 3,089 bytes recovered, 1,536 come from shrinking the
24-slot queue from 136 to 72 bytes per slot. The other 1,553 are net savings
outside the queue, primarily fixed strings moved into flash. Program storage
changed from 25,552 to 25,348 bytes. This is not a stack measurement. Build
configuration and later code changes can affect this figure.
Reassess memory after all 24 sensor inputs are installed and exercised.
