# DragTreePanelTest

Standalone bench prototype for a Waveshare RGB-Matrix-P4-64x32 panel and the Waveshare ESP32-S3-RGB-Matrix controller. It is not DragMC firmware and must not be used to control a real race. The original single-panel sketch was demonstrated on actual hardware; the operator also viewed the winner flag and foul X. Record verification of the latest non-pro amber change separately. Two-panel chaining, race-controller integration, visible-light timing, and venue readability remain unverified.

One panel is treated as a 32-by-64 portrait display with two independent 16-by-64 lanes. An experimental two-panel build provides four lanes across two portrait panels. Pre-stage and stage are small white circles, followed by three large amber positions. The non-pro sequence illuminates one amber at a time. GO fills a lane green and FOUL fills it red. A foul remains latched until that lane is cleared or the whole display is reset. Startup is blank, and brightness starts at 16 on a 0-255 scale.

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

**Arduino IDE bench setup:** Select **Waveshare ESP32-S3-RGB-Matrix** and install **ESP32 HUB75 LED MATRIX PANEL DMA Display 3.1.1** (MrCodetastic), plus Adafruit GFX and its Adafruit BusIO dependency. Open `DragTreePanelTest.ino` directly without copying in the bundled Waveshare driver. Check **32 MB flash**, **OPI PSRAM**, **Hardware CDC and JTAG**, and **USB CDC On Boot: Enabled**. This board profile and installed HUB75 library have been compile-tested in the IDE; that does not verify upload, DMA initialization, or physical refresh.

**Alternate build used for the original CLI checks:** Waveshare's examples bundle their own HUB75 driver next to the sketch. To reproduce that separate build:

1. Install the ESP32 Arduino board package and Adafruit GFX Library with its Adafruit BusIO dependency. Waveshare recommends ESP32 Arduino 3.3.7; this prototype was compiled with 3.3.12, Adafruit GFX 1.13.0, and BusIO 1.17.4.
2. Copy this directory to a separate build location, keeping the folder name `DragTreePanelTest`.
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
