# DragWin v0.11.0-beta.1

Builds marked "candidate" are for evaluation, not published releases.
Extract the entire ZIP before starting DragWin. For a controller-free trial,
run Start-Demo.cmd. Use the x64 package on Intel or AMD Windows PCs.

## Moving from v0.10.0-beta.2

1. Back up your database and keep your previous installation. Extract to a new folder.
2. Update DragWin first. Use File > Update Controller Firmware with the
   correct board connected (Programming Port on Due). The packages are
   Mega 0.6.14 and experimental Due 0.1.7. Hardware arming requires protocol
   12 or 13; both supplied controllers use the compact printable protocol 13.
3. Verify lane selection, installed sensors, polarity, tree, start mode,
   track distances and dial-ins before running a pass. See COMMISSIONING_CHECKLIST.md.

## Changes

- Repeat practice passes and adjust session dial-ins without changing the saved defaults.
- Compare pass results in larger type. Four decimal places are display precision,
  not a guarantee of timing accuracy.
- Each pass requires arming. Improved result recovery and DNF handling.
- Mega polling improvements and reduced static memory use. The Due uses
  interrupt capture. DragWin reports available controller firmware updates.
- Optional single-panel HUB75 mirror for lanes 1 and 4. Conventional outputs
  remain enabled and are the default. DragMC remains the timing authority.

## Hardware limits

The HUB75 mirror is experimental. The Waveshare needs a separate DragTreePanel
0.1.0 sketch from the matching source tree. See HUB75_SETUP.md. Never connect
Mega D18 directly to IO46: level shift from 5 V to 3.3 V. The one-way link
cannot tell DragMC whether a light appeared. Stop the race if the display fails.

The six-sensor, single-lane venue trial preceded protocol 13. Two-lane bracket
racing at the track, four-lane timing under load and display latency still need
validation. No maximum vehicle speed is certified.
