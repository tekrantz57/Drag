# DragTreePanel 0.1.0

Display firmware for a Waveshare RGB-Matrix-P4-64x32 panel and the Waveshare ESP32-S3-RGB-Matrix controller. It is not DragMC firmware and must not be used to control a real race. Standalone demo and one-way Due mirror modes have been exercised on one physical panel. The demo includes a winner flag and foul X.

One panel is treated as a 32-by-64 portrait display with two independent 16-by-64 lanes. An experimental two-panel build provides four lanes across two portrait panels. Pre-stage and stage are small white circles, followed by three large amber positions. The non-pro sequence illuminates one amber at a time. GO fills a lane green and FOUL fills it red. A foul remains latched until that lane is cleared or the whole display is reset. Startup is blank, and brightness starts at 16 on a 0-255 scale.

## DragMC one-way mirror (bench only)

The standalone USB LINK TEST sequence was verified on one physical panel. The
DragMC UART link is a separate test. Use one panel and select a physical pair.
The examples below use the original **1 and 4** layout.

1. Leave the signal disconnected for uploading. Upload this sketch to the Waveshare.
2. Use the current DragWin and install the **Mega 0.6.15** or **Due 0.1.8**
   package via File > Update Controller Firmware (Due: Programming Port).
   No sketch switch is required. Keep D18/D19 reserved for Serial1.
   In Configure > Race and track settings > Race > Tree output, choose
   **Conventional + HUB75**. This saved preference takes effect at the next
   lamp test or hardware arm, including tournament heats. Conventional is
   the default. Both options drive the seven-pin outputs. The panel option
   mirrors the selected pair (1 and 4 only in four-lane mode). No panel
   firmware change is needed. For 2 and 3, substitute 2 for 1 and 3 for 4 below.
3. Power down both boards. Connect controller GND to Waveshare GPIO header GND.
   **Due:** connect TX1 (D18) directly to IO46.
   **[Mega](https://store.arduino.cc/products/arduino-mega-2560-rev3): never connect D18 directly to IO46.**
   Use a 5 V to 3.3 V logic level shifter rated for 250 kbaud between TX1 (D18)
   and IO46. DragWin asks for confirmation once per Mega connection before use.
   Follow pin labels, not cable colors. Leave IO45 and 3V3 disconnected. IO46 is a
   [boot strap](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf);
   disconnect the signal before flashing the Waveshare. Power both normally.
4. On the Waveshare USB console (115200, newline), send `LINK MC` once
   from standalone mode. The old `LINK DUE` command and saved setting still work.
   The panel remembers this selection across power cycles.
   It boots blank and unsynced, never restoring old lamps or race state.
   `STATUS` shows `MODE LINK MC` when selected. If the panel restarted during
   a session, end it and start a fresh test or pass after the panel has booted.
   USB commands `STOP` and `RESET` exit link mode and restore standalone startup.
   Closing the DragWin test, a race ending or a communication timeout does not
   change the saved mode. A storage warning means the selection may not persist.
   `DEMO`, `LINK RX` and `LINK TEST` are never saved.
   Connect DragWin to the controller (Due: Programming Port). Open Light Tree Test **after**
   entering link mode. Check `STATUS` on the Waveshare for `LINK SYNCED`.
   Toggle lane 1 (left) and 4 (right). Test mode shows seven separate circles
   in conventional order, even for All On. Test red can be switched off.
5. Check All Off and close the test. Expect blank and unsynced. Reopen the test,
   light green, then disconnect only the signal. Expect blank after 150 ms
   plus rendering/refresh. Restoring traffic alone must not relight green.
   Close and reopen the test to resync. After a DragMC reboot also send `STOP`
   then `LINK MC` before restarting the test (session numbers restart).
6. For simulated passes use only lanes 1 and/or 4. Arming starts a fresh
   session. Heats including lanes 2 or 3 do not drive this bench mirror.
   Verify staggered bracket starts, Pro, foul, reset and result clearing against
   the conventional outputs. The panel cannot stop a race if the link fails.

DragMC sends 250000 baud 8N1 on Serial1, one 22-byte line (880 us wire
time) per change and every 50 ms while active. It skips waiting for buffer
space and retries with the latest state. This is not a measured visible delay.
The USB protocol below also applies on the wire, LF only. Blank B sync and T
snapshots are exclusive to lamp tests; S/D race sessions retain the foul latch.
X ends either session. The first sync must arrive before any lights can appear.
No return channel, availability interlock or display compensation yet.

## Panel refresh bench record 2026-12-23

One Waveshare P4 64x32 panel, ESP32-S3-RGB-Matrix, standalone `DEMO`.
Post-v0.11.0-beta.1 experiment. Keep **4 bits per channel at 16 MHz**.
Double buffering stayed on, startup brightness stayed at 16/255 and the
controller link stayed at 250000 baud. No DragMC timing changes.

| Bits/channel | Requested pixel clock | STATUS refresh_hz | Calculated frame period | Observation |
|---|---|---:|---:|---|
| 8 | Default | 76 | 13.16 ms | Earlier single-panel baseline |
| 4 | 10 MHz | 651 | 1.54 ms | Demo looked good; fallback setting |
| 4 | 20 MHz | 1302 | 0.77 ms | Unreadable; rejected |
| 4 | 16 MHz | 1041 | 0.96 ms | Readable demo; selected |

The driver's calculated rate rose about 13.7 times over the earlier baseline.
Neither the actual pixel clock nor time from scheduled green to visible light
was measured. This does not establish reaction-time accuracy or dual-panel
performance. The Waveshare build and both panel-count host tests passed.

## Bench record 2026-12-20

DragWin, Due 0.1.5 (bench option on), one Waveshare panel reporting 76 Hz.
TX1 D18 to IO46 plus common ground as above. For simulated beams, connect
each input to ground through its own 10 kOhm resistor. Jumper the input to
Due **3.3 V only** for blocked, remove the jumper for clear. Lane 1 pre/stage:
A0/A1 (breadboard rows 10/20); lane 4: D50/D51 (rows 5/15).

- USB LINK TEST passed. Light Tree Test operated seven left lamps and the
  right sequence. Removing TX with green lit blanked the panel. Reconnecting
  did not restore stale green; closing and reopening the test resynced it.
- Manual practice: both whites required before Start Tree enabled. Full Tree
  showed one amber at a time, then green. Early stage release produced red.
- Bracket, 2.000 s left / 1.000 s right: Due logged green at 891277 and
  892277 ms, respectively. Both timed out without finish pulses.
- Reversed dials: right red-lit at -0.254039 s reaction. Left continued to
  green 2.500 s after bracket start. The controller awarded lane 4 the win
  over lane 1's DNF. Confirm that rule with Randy; no scoring change made.
- D51 was quarantined for noise during handling. Reset Counts restored it.
  Repeat with 0.1.7 to verify the new arm rejection and operator warning.

These are controller event timestamps and visual observations, not optical
latency measurements. No finish sensors, real cars or tournament progression
were tested in this exercise.

## USB link bench test

This USB diagnostic runs on the panel alone. No Mega/Due connection or DragWin change is needed.
With the usual panel power and USB serial monitor at 115200 baud, newline or CRLF:

1. Send `RESET`, then `LINK TEST`. The sketch feeds simulated controller frames to the receiver every 50 ms.
2. Watch the left side stage first and count down one amber at a time. The right side stages later. At three seconds expect green on the left and all three Pro ambers on the right, then a right-side foul. This mixed pattern exercises both rendering paths, not a real race format.
3. Traffic stops at five seconds. Both sides should go completely dark shortly afterward. `STATUS` should show `LINK UNSYNCED`. Send `STOP` to return to ordinary commands. In link mode use uppercase commands; `STOP` and `RESET` blank the screen, unlike ordinary demo STOP.

`LINK RX` instead accepts scripted snapshots over USB. Link mode suppresses ordinary bench commands, animations and text. The receiver never starts a countdown itself. One panel displays protocol slots **1 and 4**. DragMC maps the lower physical lane to slot 1 (left) and the higher to slot 4 (right), even for a bye. Manual demo commands still use 1 and 2. Two-panel bench mode displays slots 1 through 4.

Provisional panel protocol, separate from DragWin protocol 13: one ASCII line
`!1OssssqqqqAABBCCDDcc`, uppercase hex fields. O is S (blank sync), D (full display), or X (blank and disarm).
The nonzero 16-bit session s increases per sync, which uses sequence q zero. D/X require increasing 16-bit sequences in that session (wrap allowed, forward difference 1..32767). AA through DD are lane 1..4 masks, bits 0..6 pre, stage, amber 1/2/3, green, red. Unused lanes and S/X masks must be zero. Only one signal or all three ambers are allowed alongside staging; a foul stays red until X, fresh sync or timeout. cc is CRC-8 (polynomial 07, initial 00, unreflected, no final XOR) over the first 19 characters.

Example pair to send back-to-back, then let the watchdog blank the panel:

```text
!1S000100000000000028
!1D000100012000001CF6
```

Invalid or stale frames do not refresh the 150 ms software watchdog. Expiry requests blanking on the next render and requires a new session. It cannot protect against a frozen ESP32 or guarantee visible-light latency. Session history is RAM-only and starts over on bench entry or reboot. Before live use: verify UART pins and levels, implement controller handshake/reset recovery and readiness interlocks, measure timing and test link loss under race load. No reaction-time offset is applied.

## Hardware and power

- Panel: [Waveshare RGB-Matrix-P4-64x32](https://www.waveshare.com/product/modules/rgb-matrix-p4-64x32.htm), specified as 5 V / 4 A and 1/16 scan. Use a suitable regulated 5 V supply and verify connector polarity and the manufacturer's power arrangement before connecting. Do not assume a computer USB port can supply the panel.
- Controller: Waveshare ESP32-S3-RGB-Matrix, ESP32-S3-N32R16. Connect the panel to the controller's HUB75 output and the panel's input connector. Consult [Waveshare's Arduino documentation](https://docs.waveshare.com/ESP32-S3-RGB-Matrix/Arduino).
- The sketch uses the vendor's P4 setting `SHIFTREG`, clock phase false, 64 x 32 pixels, one panel, double buffering, and these Waveshare S3 pins: R1/G1/B1 = 4/5/6; R2/G2/B2 = 7/15/16; A/B/C/D/E = 18/8/3/42/9; LAT/OE/CLK = 40/2/41. These are controller-specific, not a general ESP32-S3 pinout.
- Logical portrait coordinates map to physical `(63 - y, x)`. The corner test will show whether the panel is physically oriented as expected; the assembled mounting may need a different rotation.

## One or two panels

`DRAG_TREE_PANEL_COUNT` in `TreeState.h` defaults to 1; change the default to 2 for the dual-panel build, or define it as 1 or 2 in the compiler settings. Other values are rejected at compile time. The single-panel build exposes lanes 1-2; the dual-panel build exposes lanes 1-4. Each panel has its own portrait coordinate mapping. The chain order and physical left-to-right placement are provisional: use `TEST` and lane commands to identify the panels before mounting them.

[Waveshare's controller guide](https://docs.waveshare.com/ESP32-S3-RGB-Matrix/Instructions-For-Use) describes cascading screens, and the [HUB75 library documentation](https://github.com/mrcodetastic/ESP32-HUB75-MatrixPanel-DMA#chaining-multiple-panels--non-standard-scan-panels-virtualmatrixpanel_t) describes a two-panel horizontal chain. The vendor driver bundled with its Arduino example also accepts a chain length. This is evidence of supported configuration, not a claim that our particular board, panels, mapping, or double-buffered refresh have been tested together.

With power off, connect controller HUB75 output to the first panel input, and its output to the second panel input, following the panel markings and manufacturer guidance. Each panel needs an appropriate 5 V power connection; the ribbon cable is not a substitute for panel power. At the stated 4 A per panel, plan for up to 8 A for two panels, with suitable wiring, connectors, and headroom for any other loads. Follow the controller's power instructions, verify polarity and grounds, and avoid connecting power sources together in an unsupported way. Test first at low brightness. Two panels require more DMA memory and can reduce refresh rate; initialization, flicker, and brightness must be checked on the actual hardware.

## Build

**Arduino IDE bench setup:** Select **Waveshare ESP32-S3-RGB-Matrix** and install **ESP32 HUB75 LED MATRIX PANEL DMA Display 3.1.3** (MrCodetastic), plus Adafruit GFX and its Adafruit BusIO dependency. Open `DragTreePanel.ino` directly without copying in the bundled Waveshare driver. Check **32 MB flash**, **OPI PSRAM**, **Hardware CDC and JTAG**, and **USB CDC On Boot: Enabled**. The refresh settings are in `PanelHardware.h`.

**Alternate build used for the original CLI checks:** Waveshare's examples bundle their own HUB75 driver next to the sketch. To reproduce that separate build:

1. Install the ESP32 Arduino board package and Adafruit GFX Library with its Adafruit BusIO dependency. Waveshare recommends ESP32 Arduino 3.3.7; this prototype was compiled with 3.3.12, Adafruit GFX 1.13.0, and BusIO 1.17.4.
2. Copy this directory to a separate build location, keeping the folder name `DragTreePanel`.
3. From Waveshare's [01_SimpleTestShapes example](https://github.com/waveshareteam/ESP32-S3-RGB-Matrix/tree/6e92fbe4f982d078150fa901fcc48e3f19b59313/example/arduino_v3.3.7/01_SimpleTestShapes), copy its `ESP32-HUB75-*` source and header files and its `platforms` directory into that copied sketch folder. Use the example's layout, rather than recursively compiling the `platforms` files as a separate Arduino library: the driver includes its platform implementation itself. The vendor driver is not redistributed in this repository.
4. Select ESP32S3 Dev Module with 32 MB flash, OPI PSRAM, USB CDC enabled at boot, and the appropriate USB mode/port. The verified CLI options were `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=32M,PSRAM=opi`. Board-specific settings and USB behavior still require a hardware check.
5. Compile and upload the copied prototype using the correct board and port. Do not upload it to a Drag race controller.

## Serial commands

Open the serial monitor at 115200 baud with newline line endings. Commands are case-insensitive. Enter one command per line; `HELP` lists the commands.

| Command | Action |
| --- | --- |
| `LANE 1 PRESTAGE ON` / `OFF` | Toggle the lane's pre-stage indicator. |
| `LANE 1 STAGE ON` / `OFF` | Toggle its stage indicator. |
| `LANE 1 AMBER 1` | Show amber position 1, 2, or 3. |
| `LANE 1 GO` / `FOUL` | Fill the lane green or red. |
| `LANE 1 WIN` | Add a WIN annotation where space permits. |
| `LANE 1 RT 0.12` | Set up to four characters of reaction-time text; `ET` and `IDLE` work similarly. Use `-` to clear text. |
| `LANE 1 CLEAR` | Clear that lane and release its foul latch. |
| `RESET` | Clear both lanes and release foul latches. |
| `STATUS` | Report display initialization, configured panel count, and the driver's calculated refresh rate (not a measurement). |
| `MODE NUMBERS ON` / `OFF` | Toggle lane numbers. |
| `MODE TEXT ON` / `OFF` | Toggle GO/FOUL text on the full-lane colors; initially on. |
| `MODE TIMING ON` / `OFF` | Toggle stored RT/ET annotations; initially off. |
| `MODE ANIMATIONS ON` / `OFF` | Toggle the foul X stamp and waving flag; initially on. |
| `BRIGHTNESS 16` | Set brightness from 0 to 255. Zero makes the display dark, including a latched foul. |
| `DEMO` | Run a nonblocking example sequence, ending with lane 1 GO and the winner flag, and lane 2 latched FOUL. |
| `TEST` | Show red, green, blue, orientation markers, and sample text for three seconds each. |
| `STOP` | Stop DEMO or TEST and retain lane states. |

GO and FOUL use larger vertically stacked letters. While those letters are
displayed, WIN and timing annotations are hidden to avoid overlapping them;
`MODE TEXT OFF` shows the annotations over the solid outcome color instead.
With animations enabled, a foul immediately fills the lane red; after half a second,
a dark-purple X appears above the lowered FOUL lettering, in the same area as
the winner flag. Each lane responds independently.
The red foul remains latched until that lane is cleared or reset. The effect is
for the standalone display prototype and does not alter race timing.
On a green lane, `LANE 1 WIN` adds a waving checkered flag near the top.
Only one lane can be marked as winner; marking another lane replaces the previous
winner. A flag appears only while the marked lane is green, never on a foul.
The flag remains until the winner changes or its lane is cleared or reset.
With animations off, fouls stay solid red and winner flags remain still.
The earlier `MODE DRIPS` command is retained as an alias for `MODE ANIMATIONS`.

Use `2` for the other lane, or `3` and `4` in a two-panel build. Text uses a compact 3-by-5 font with characters `0123456789ADEFGILNOPRSTUW.-:` and no spaces; it is an experiment, not a guarantee of readability. Timing and WIN annotations are hidden during amber states so they do not cover the lights. RT takes priority over idle text when both occupy the bottom area. Reset clears lane data, but leaves display modes and brightness as selected. DEMO and TEST clear lane data when started, and refuse to start while any foul is latched. DEMO exercises lanes 1 and 2; test lanes 3 and 4 separately with commands. Manual lane commands stop a running sequence.

## First bench session

1. With power disconnected, check the power polarity, HUB75 input direction, cable seating, and controller connections. Start at the default low brightness.
2. Power up and verify the ready message and blank display. Send `STATUS` to confirm the configured panel count and driver initialization. If initialization fails, `HELP` and `STATUS` remain available, but display commands are rejected. Run `TEST`: the marker screen has red at logical top left, green top right, blue bottom left, and white bottom right, plus lane numbers and a center marker. Check color, placement, flicker, and text from the intended viewing distance.
3. Run `DEMO`, confirm the independently latched red and green lanes, then use `RESET`. Try individual commands and confirm a fouled lane rejects GO until cleared.
4. Record what actually happens, including power supply, orientation, visibility, and any flicker. The software timestamps and double buffering do not establish physical light-on timing.

## Future integration

Keep race timing and race decisions in the authoritative controller; this display should consume state, not decide starts or winners. A future interface should identify lanes and panels, frame and validate messages, handle reconnects and stale state, explicitly reset latched fouls, and define a safe display on communication loss. Synchronization and wiring should be designed and tested before integration. Do not assume this prototype's serial commands are a production protocol.
