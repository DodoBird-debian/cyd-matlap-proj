# CYD MiniMat — complete engineering handoff

Prepared **2026-12-07**, Asia/Baghdad. This document is intended for the next developer or coding agent to continue without needing the earlier chat.

**Firmware baseline:** [`a76a716`](https://github.com/DodoBird-debian/cyd-matlap-proj/commit/a76a7163a68e9e36947e972ea3f1af9cfcb7f1ca), “Wait 50 ms before registering a fresh touch position.” Later documentation commits do not imply another firmware flash. Repository: <https://github.com/DodoBird-debian/cyd-matlap-proj>, public, branch **`main`**. Local workspace: `/home/dodobird/Dev/cydmatlap`.

## 1. Read this first

1. The board was last flashed with the **actual interpreter**, target `cyd`, not either diagnostic sketch. The latest recorded boot, Serial REPL, editor retention, touch calibration and four-name splash passed. See [touch-settle.log](docs/verification/touch-settle.log).
2. The latest user request was to ignore the unstable start of a touch: **wait 50 ms, then register a fresh position**. This is implemented and flashed. Timing/state tests pass; the user has not yet confirmed that the original first-touch jump is gone on the physical panel. That confirmation is the first remaining check.
3. Preserve the touch setup: **raw controller X 280..3850, Y 570..3770; swap X/Y; display rotation 3; XPT2046 rotation 1; calibration reference rotation 1**. Because samples are swapped before normalization, the production calibration initializer is **`{570,3770,280,3850,true,1}`**. Do not put the original X bounds into the post-swap X slot.
4. Hardware is now identified: **red GPIO4, green GPIO17, blue GPIO16, active LOW; LDR GPIO34**. Nevertheless, **the normal interpreter still has RGB and LDR disabled in both its static defaults and latest recorded saved settings**. They were exercised in separate diagnostics. Known wiring and activated production settings are different facts.
5. Preserve user data. The current editor is recovered from LittleFS independently of named scripts. The last recorded buffer was **376 bytes** under `lab03_plotting.m`, not the pristine bundled example. Do not replace it with the repository's lab source just to obtain a clean test run.
6. Normal application uploads preserve NVS and LittleFS with this partition layout. The merged full image overwrites the NVS address range. Several older verification tools overwrite bundled files, manipulate settings, or assume an otherwise clean board. Read the test matrix before running them.
7. One local schematic image is deliberately still **untracked**: `ChatGPT Image Nov 29, 2026, 08_04_51 PM.png`. Preserve it; do not run blanket cleanup or include it in a public commit by accident. The manual PDF is another local reference and is ignored.
8. This handoff was prepared without opening Serial, resetting, reflashing, or changing settings on the device. The connected device was enumerated as `/dev/ttyUSB0`; runtime values below are the **last recorded** values, not a fresh live interrogation during documentation work.

### Navigation

- [Purpose and requested result](#2-purpose-and-requested-result)
- [Current state and evidence](#3-current-state-and-evidence)
- [Source map and architecture](#4-source-map-and-architecture)
- [Hardware wiring](#5-hardware-wiring)
- [Touch calibration and history](#6-touch-calibration-and-history)
- [50 ms touch-settling change](#7-the-latest-change-50-ms-touch-settling)
- [RGB and LDR findings](#8-rgb-and-ldr-findings-and-production-integration)
- [UI, scripts and persistence](#9-ui-scripts-and-persistence)
- [Build, flash and restore](#10-build-flash-and-restore)
- [Testing procedures and tool effects](#11-testing-procedures-and-tool-effects)
- [Interpreter fixes and limits](#12-interpreter-fixes-and-remaining-compatibility-limits)
- [Next work and completion criteria](#13-next-work-and-completion-criteria)
- [Troubleshooting and working conventions](#14-troubleshooting-and-working-conventions)
- [Chronology and evidence index](#15-chronology-and-evidence-index)

## 2. Purpose and requested result

The user wanted a fully usable, standalone Arduino/PlatformIO C++ firmware for a **2.4-inch CYD, ILI9341 320×240 plus XPT2046 resistive touch**: an educational **MATLAB R2011-style mini-interpreter**, editor, compact on-screen keyboard, console and plots. It must fit ESP32 DRAM alongside the display/touch libraries. **Do not port GNU Octave.**

Required interpreter families were matrix arithmetic (`+ - * .* / ./ ^ .^ ' :`), constructors and maths (`linspace zeros ones sin cos exp sqrt abs angle sum mean`), control flow (`for while if/else end`), and plotting (`plot stem hold grid title xlabel ylabel figure clf`). Specific lab functions include `conv fft ifft filter tf step`. The implementation also provides more operators/functions and a bounded symbolic subset, but is not full desktop MATLAB or its toolboxes.

Storage/I/O requirements: LittleFS `.m` scripts; ten examples provisioned on first boot; USB Serial loading/saving/running; editing on the panel. Main views are the editor/keyboard, menu/files/labs/settings, plots/console, and later workspace, matrix, command and guided-lab views.

The original execution order was core interpreter + Serial/LittleFS first, then UI/touch/plots, then real compilation/flashing and execution of all ten labs without heap/stack crashes. These stages were implemented and have recorded acceptance runs. The manual is locally named `only first 7 exp.pdf`, but the [manual audit](docs/lab-coverage.md) identifies **ten experiments**. Bundled guides are adaptations, not every manual exercise or homework solution verbatim.

Later user requirements included a public GitHub project, persistent screen settings, optional inverse LDR brightness, splash pages, repeated interpreter bug hunts, hardware-only diagnostics, touch tracing/calibration, four corrected student names, and the 50 ms first-touch delay.

### Requirement status

| Requirement | Actual status and scope |
| --- | --- |
| Lightweight C++ parser and complex matrix engine | Implemented in `lib/MiniMat`; no Octave dependency |
| Syllabus operators/control flow/maths | Implemented within documented 2D/float/resource limits; native and board assertions recorded |
| Signals/control functions and plotting | Implemented; lab/numerical/device checks recorded; bounded SISO control subset |
| Editor, keyboard, menu, console, plots | Implemented and software-dispatch/LCD checked; user also supplied real touch feedback |
| Ten first-boot scripts and Serial transfer | Implemented; historical provisioning/readback/execution checks exist |
| All ten labs execute | Historical repeated 10/10 runs; restored interpreter also passed 10/10 on Dec 7 before the settling-only change |
| Current physical touch orientation/range | User confirmed orientation and corrected ranges; native mapping, board metadata and actual touch samples support them |
| First-touch jump fixed on real panel | 50 ms implementation flashed; native boundary tests and board boot/REPL checked; **user confirmation pending** |
| Persistent settings | Production NVS blob, editor recovery and independent diagnostic namespaces implemented; reboot tests recorded |
| RGB and inverse LDR hardware | Pins/polarity identified and diagnostic tests recorded; **not enabled in the normal interpreter yet** |
| Splash | Two seconds green double-size title; two seconds four English names; restored application/LCD checked |
| Full MATLAB compatibility | Not a deliverable achieved; explicitly an educational subset |

## 3. Current state and evidence

### Last recorded production device state

From [ready.log](docs/verification/ready.log) and [touch-settle.log](docs/verification/touch-settle.log):

```text
READY heap=302236 min_heap=292180 stack=23968 file=lab03_plotting.m view=0 bytes=376 fs=1 scroll=0 dirty=0 input=0
DEVICE rotation=3 touch_rotation=1 cal=570,3770,280,3850 swap=1 reference=1 phase=ready rgb=-1,-1,-1 active_low=0 led_enabled=0 ldr=-1 dark=4095 bright=0 auto=0 duty=180 adc=-1 pwm=180 inversion=1 theme=dark auto_active=0 ldr_mode=inverse
```

This means the editor was open, filesystem mounted, input inactive, and recovery clean. RGB output and LDR sampling were disabled; manual backlight duty was 180. The `active_low=0` field is part of that disabled saved configuration; it does **not** contradict the subsequently identified active-low physical LED circuit. Stack/heap fields are diagnostics from that run, not guaranteed constants for later workloads.

### Current release artifacts

Authoritative hashes and source fingerprints: [manifest.json](docs/verification/manifest.json).

| Image | Bytes | Flash address | SHA-256 |
| --- | ---: | --- | --- |
| `output/firmware/minimat-cyd-2.4-app.bin` | 848064 | `0x10000` | `3b32c0149c42847221d6d2533f6a6cd65e54399544315a66109645d9e25ca840` |
| `output/firmware/minimat-cyd-2.4-full.bin` | 913600 | `0x0` | `f949637d498d2e0418f28b3f478670e2883e9065808b821f75520b2458beed73` |

Latest recorded build: **29,896 bytes static RAM**, **847,693 bytes program flash**. The application file size differs from the reported program-flash number because it is a packaged ESP image. Do not confuse static RAM usage with remaining runtime heap.

The diagnostic manifests retain source fingerprints from their older builds; shared parent headers changed later, so those historical source hashes are not expected to match every file in the current checkout. Their active-target notes have been corrected to point to the production interpreter.

The broad interpreter/workflow/resource evidence mostly dates to Nov 29. The Dec 7 interpreter return checks names/calibration and 10/10 labs. The subsequent settling-only firmware was checked with timing/device tests, boot/Serial/editor checks. The older repeated lab log is not a claim that the latest firmware binary independently ran that exact three-run test after every later UI change.

## 4. Source map and architecture

| Path | Responsibility |
| --- | --- |
| [src/main.cpp](src/main.cpp) | Arduino entry points, UI views/drawing, touch polling, Serial protocol, LittleFS, recovery, settings, backlight/status LEDs, execution callbacks |
| [include/DeviceConfig.h](include/DeviceConfig.h) | Current static display/touch defaults, splash title/names, optional GPIO defaults, settings profile |
| [lib/DeviceSupport/DeviceSupport.h](lib/DeviceSupport/DeviceSupport.h) | Coordinate mapping/fitting, new `TouchPress` gate, GPIO validation, brightness mapping, phases and checked settings encoding |
| [lib/DeviceSupport/PlotMath.h](lib/DeviceSupport/PlotMath.h) | Finite plot bounds/clipping and coordinate conversion |
| [lib/MiniMat/MiniMat.cpp](lib/MiniMat/MiniMat.cpp), [MiniMat.h](lib/MiniMat/MiniMat.h) | Lexer, recursive-descent expressions, statement execution, values/workspace, builtins, indexing, closures, plots and errors |
| [lib/MiniMat/Symbolic.cpp](lib/MiniMat/Symbolic.cpp) | Bounded symbolic representation and operations |
| [lib/UiSupport/UiSupport.h](lib/UiSupport/UiSupport.h) | Bounded editor/history/selection and plot interaction models |
| [data/](data) | Ten `.m` labs plus `two_resistors.m` helper |
| [include/BuiltinLabs.h](include/BuiltinLabs.h) | Embedded sources generated by `tools/embed_labs.py` |
| [include/LabGuides.h](include/LabGuides.h) | Parameterized lab guides, validation, generated personal scripts |
| [debugging/src/main.cpp](debugging/src/main.cpp) | Separate LDR/LED diagnostic application |
| [debugging/src/touch.cpp](debugging/src/touch.cpp) | Separate trace/accuracy application; not the current main firmware |
| [debugging/src/TouchAccuracy.h](debugging/src/TouchAccuracy.h) | Measured raw bounds and nine accuracy targets |
| [tools/](tools) | Build/test/USB/capture/provisioning utilities; read their side effects below |
| [tests/](tests) | Native C++ and `.m` regression corpora |
| [docs/verification/](docs/verification) | Production firmware evidence and source/binary manifest |
| [debugging/verification/](debugging/verification) | Diagnostic evidence; not proof that production GPIO settings are enabled |

`mm::Value` uses `std::complex<float>`. Its backing vector is addressed internally as `r*cols+c`; MATLAB linear indexing is separately implemented as **one-based column-major**. Do not change one representation assuming the other is identical. Values also carry character/logical/function/transfer/symbolic metadata. Unsupported combinations must raise errors instead of losing that metadata silently.

`mm::Engine` owns the workspace, plot model, output list, source name and callbacks. `run`, `eval`, `call`, and `checkpoint` are the main entry points. The UI supplies output, script reading, input, cooperative execution ticks and stack/heap guards. Normal execution remains cooperative so Serial, STOP and touch can be serviced. Named functions have private workspaces; anonymous handles retain immutable captures and definition-file tokens.

The Arduino loop stack is explicitly **32,768 bytes**. The runtime guard stops nested execution before stack headroom falls below **10,000 bytes**, and samples heap headroom at **18,000 bytes**. Preserve those safeguards when refactoring parser depth or callbacks.

## 5. Hardware wiring

Target profile: **ESP32-2432S024R / 2.4-inch CYD**, ILI9341, resistive XPT2046. Recorded MCU: ESP32-D0WD-V3 revision 3.1, 4 MiB flash. The supplied schematic labels an ESP32-WROOM-32D design. Do not substitute the common 2.8-inch S028R pin map or an ST7789 driver.

| Function | GPIO / setup |
| --- | --- |
| Shared HSPI SCLK | 14 |
| Shared HSPI MOSI | 13 |
| Shared HSPI MISO | 12 |
| TFT CS | 15 |
| TFT DC | 2 |
| TFT reset | No assigned GPIO (`-1`) |
| TFT backlight | 27; LEDC channel 0, 5 kHz, 8-bit; last duty 180 |
| XPT2046 CS | 33 |
| XPT2046 IRQ | 36; schematic supplies external pull-up |
| LED red | **4**, active LOW |
| LED green | **17**, active LOW |
| LED blue | **16**, active LOW |
| LDR divider input | **34**, ADC1 input; use INPUT, not an internal pull-up |

TFT_eSPI is pinned to **2.5.43** and uses **`ILI9341_2_DRIVER`**, 240×320 native dimensions and a landscape rotation. SPI frequency is 40 MHz. XPT2046 is pinned to Git tag **v1.4**, recorded dependency commit `d57f64c8b5f2bc5b8d10d121550806eeff7b06d9`.

### Shared-bus trap

TFT_eSPI leaves HSPI configured for transmit-only drawing. Arduino SPI transactions used by XPT2046 do not restore all those bits. Before touch transfers, `prepareTouch()` deasserts TFT CS and sets:

```cpp
SPI_USR_MOSI | SPI_USR_MISO | SPI_DOUTDIN
```

in `SPI_USER_REG(HSPI)`. Keep this in the production and diagnostic readers. Removing it can produce bad touch reads even though the display still works. Touch is initialized on `tft.getSPIinstance()`.

The compiler's TFT_eSPI `TOUCH_CS` warning refers to that library's own touch helper. This project uses the separate XPT2046 library; do not enable another conflicting touch implementation merely to silence the warning.

### Display colours

The user reported white background/purple text, i.e. apparent inverted colours. The confirmed default is **inversion ON**, dark theme, screen rotation 3. Inversion and theme are separate persistent settings. LCD memory readback can verify the pixels written, but does not establish the optical inversion seen by a person.

## 6. Touch calibration and history

### How the final values were obtained

1. The early firmware used generic raw endpoints 200..3800 on both axes, no swap. Display rotation was corrected to 3 while XPT2046 sampling rotation stayed 1.
2. The user reported a roughly 90-degree touch mismatch and explicitly requested swapping X and Y.
3. A separate `touch-debug` sketch was built. It paints coloured trails, reports raw X/Y/Z, and records lifetime minima/maxima of **controller axes before any display swap**. Valid physical pressure is 400..8190 and raw axes must be 0..4095.
4. The user first reported X 380..3750 and Y 630..3650, then immediately corrected them to **X 280..3850 and Y 570..3770**. The first pair is superseded and must not be restored.
5. The corrected range was applied to the touch-only sketch with nine crosshairs and numeric pixel errors. Corner checks and 36 target round trips passed. A real board run observed physical samples and lifetime bounds **X 281..3844, Y 570..3769**, close to the supplied endpoints; these survived SAVE and reboot. See [touch-status.json](debugging/verification/touch-status.json) and [touch-hardware.log](debugging/verification/touch-hardware.log).
6. The user confirmed the orientation/accuracy as “perfect” and requested returning to the actual interpreter. The same calibration was transferred to `DeviceConfig.h` and verified in the main application's `DEVICE` response.
7. The user subsequently reported that the first touch briefly lands elsewhere before settling. The latest change addresses that timing problem without changing these spatial bounds.

### Correct representation

```cpp
ScreenRotation = 3;
TouchRotation = 1;
TouchCalibration{570, 3770, 280, 3850, true, 1};
// fields: x0, x1, y0, y1, swapAxes, referenceRotation
```

`device::mapTouch` swaps the raw samples first, then normalizes using its calibration fields, then flips both pixel axes if screen rotation differs from the reference. Consequently, with the current rotations:

```text
sx = clamp(round((rawY - 570) * 319 / 3200), 0, 319)
sy = clamp(round((rawX - 280) * 239 / 3570), 0, 239)
pixelX = 319 - sx
pixelY = 239 - sy
```

The implementation uses `lround`; do not replace it with truncation and expect identical boundary pixels. For example, raw `(280,570)` maps to `(319,239)`, raw `(3850,3770)` to `(0,0)`, and raw `(2000,2000)` to `(176,124)`.

To explicitly restore the production mapping over Serial, if needed:

```text
CAL 570 3770 280 3850 1 1
```

`CAL RESET` uses the current static profile. Interactive four-cross calibration remains available from MENU → Display / touch / brightness → Calibrate touch. Its fitting code checks swapped/reversed axes and rejects a poor fit. Changing the static touch profile updates only saved calibration during migration, preserving unrelated preferences. Saved manual calibration can otherwise override defaults; always read `DEVICE` after an upgrade.

### Accuracy sketch procedure

```sh
.venv/bin/pio run -d debugging -e touch-debug -t upload --upload-port /dev/ttyUSB0
.venv/bin/python debugging/verify_touch.py
```

Then leave Serial tests stopped and manually tap the centres of targets 1..9. The nearest target is selected on first contact and held for that stroke. The footer gives `dx`, `dy` and Euclidean pixel distance; positive offsets mean right/down. A large error can select a different nearest target, so inspect the highlighted number rather than assuming it is the intended one. This is a diagnostic, not an automatic accuracy guarantee.

The canvas's HUD refreshes over the top area. Ink is retained in LCD memory until CLEAR/reboot; no unbounded stroke history is allocated. `CLEAR` retains lifetime limits. `RESET LIMITS` explicitly erases them. `SAVE` forces a checked NVS write; automatic saving occurs after release with a one-second rate limit or every five seconds while continuously drawing. A power cut before a pending write can lose the newest extrema.

`DOT rawX rawY` is deliberately synthetic: it exercises mapping/rendering but never contributes to physical counters or lifetime limits. The verifier uses it for corner/clipping/pixel checks, preserves actual limits, enables swapping and reboots to a fresh canvas. It is not a physical stylus test. The diagnostic touch reader does **not** use the latest production `TouchPress` settling gate, so passing this sketch alone cannot prove the production first-touch timing fix.

Restore the interpreter afterwards with the root `cyd` upload. Do not leave a diagnostic flashed when the user requested the real MATLAB program.

## 7. The latest change: 50 ms touch settling

Source: `device::TouchPress` in [DeviceSupport.h](lib/DeviceSupport/DeviceSupport.h), used by `pollTouch()` in [main.cpp](src/main.cpp). Tests: [tests/device.cpp](tests/device.cpp); evidence: [device-tests.log](docs/verification/device-tests.log), [touch-settle.log](docs/verification/touch-settle.log).

Behavior:

1. Detect a new physical contact and start a timestamp. Do not dispatch or retain its initial coordinate.
2. Continue normal loop/Serial/execution servicing; there is no blocking `delay(50)`.
3. If the contact releases before 50 ms, discard it. A later press starts a new window.
4. After at least 50 ms, restore the shared SPI mode and call `getPoint()` for a fresh sample.
5. Reject pressure outside 400..8190 or coordinates outside 0..4095. An invalid final sample restarts settling rather than dispatching it.
6. Accept one event for that contact before calling the handler, so nested execution callbacks cannot dispatch the same held press again. A held finger does not repeatedly type keys. Release rearms it.
7. Preserve the older minimum 120 ms interval between accepted presses. The first press has no fictitious previous-press cooldown; unsigned subtraction handles `millis()` rollover.
8. A contact already held at startup remains suppressed until release, matching the earlier startup behavior.

The main interpreter already dispatched one event per press; this change does not introduce continuous drag tracking or change the separate trace sketch's drawing rate. `RAWTOUCH` and `TAP` injection bypass the physical settling gate. Their passing checks cannot prove first-contact electrical stability.

### Required physical acceptance now

With the **main interpreter** loaded and no automated test controlling the board:

1. At several panel locations, touch and hold without sliding. Confirm the first registered action is at the settled position, without an initial wrong key/menu action.
2. Tap representative keyboard keys, RUN/BACK, MENU, and small controls near different edges. Confirm calibration and orientation stayed correct.
3. Release and tap again; verify one action per press. Very brief contacts under 50 ms are intentionally ignored.
4. Hold a key or button for about a second; verify no duplicate action. Make a fast sequence of deliberate separate taps and assess whether the retained 120 ms cooldown is acceptable.
5. Try the settings calibration flow and Stop during a running script only when the editor is backed up. Confirm waiting 50 ms does not make cancellation unusable.
6. Report whether the original jump disappeared. If it remains, log pressure/raw X/Y versus elapsed contact time before choosing another threshold, median sampling or release debounce. Do not randomly change the confirmed axis swap/rotation to treat a temporal problem.

No controlled physical first-touch stability observation exists yet for this firmware. The handoff must not claim that a native state-machine test proves that real symptom fixed.

## 8. RGB and LDR findings and production integration

### LED facts

The supplied schematic shows separate 1 kΩ paths to a common +3.3 V anode. **LOW is on, HIGH is off.** User-confirmed colours are red=4, green=17, blue=16. The diagnostic's button/mask order is **green17, red4, blue16**; the production `RGB` command is **R,G,B order**. Thus the production configuration, when intentionally enabling it, is:

```text
RGB 4 17 16 1
```

Do not send `RGB 17 4 16 1`; that swaps red and green. The user initially suspected red went out when another channel was on, then corrected this: it stays on but is **much weaker**. Eight independent output-latch patterns passed. Output latches do not measure LED current or prove perceived brightness. There is no established software mutual-exclusion bug, and no brightness compensation has been added. If brightness balance is later required, measure/compare the real channels before adding PWM or changing resistors.

### LDR circuit and direction

GPIO34 connects to **R15 1 MΩ to +3.3 V**, with **R19 1 MΩ and photoresistor R21 GT36516 in parallel to ground**. The user's early `1mOhm` wording is clarified by the schematic's `1M` markings: these are megaohms.

```text
Rbottom = 1 MΩ || RLDR
V34 = 3.3 V * Rbottom / (1 MΩ + Rbottom)
```

Brighter light lowers photoresistor resistance and the ADC reading. The theoretical dark/open-LDR limit for the stated 3.3 V divider is about **1.65 V**, not 3.3 V. This is a circuit calculation, not a measured calibration voltage.

The user's “600v when covering” was treated as an ADC-scale observation, not 600 volts. A saved 11 dB diagnostic range **0..618** was subsequently read back. A later 0 dB run observed **0..839**. These are different lighting moments, not a controlled gain/accuracy comparison.

### ADC findings

- ESP32 native readings remain **12-bit, 0..4095**. Do not create fake precision by expanding counts to 16 bits.
- At 11 dB attenuation, the SDK returned about **142 mV even at raw zero**; at 0 dB it returned about **75 mV at raw zero**. Therefore the diagnostic screen shows FLOOR/CEILING at saturation, rather than presenting those offsets as precise measured voltages. Serial exposes both the SDK estimate and floor/ceiling flags.
- The LDR/LED diagnostic now defaults to **0 dB** and offers **0 / 2.5 / 6 / 11 dB**. `ATTEN 2` means 2.5 dB. Lower attenuation gives more counts for low voltages but can saturate when dark; use a higher attenuation if CEILING appears.
- The diagnostic averages 16 raw samples and four separate calibrated millivolt samples. Those averages are not the exact same individual conversion. The divider is high impedance and the ADC has noise/nonlinearity limitations; this is not a lux meter.
- Saved ranges are mode-specific (`range0`, `range2`, `range6`, `range11` in `cyd-debug`); legacy `range` is used as the old 11 dB fallback. Changing attenuation resets live min/max and loads the saved range for that mode. The selected attenuation itself currently starts at 0 on reboot; it is not a persistent mode preference.
- The normal interpreter still configures **11 dB** when LDR sampling is enabled. Do not copy a 0 dB range into that 11 dB mapping without changing and validating the production sampling setup too.

### Current production gap

`config::StatusRgb` is still `{-1,-1,-1,false}` and `config::Backlight` is still `{-1,4095,0,false,180,40,255}`. Latest `DEVICE` also reports `led_enabled=0`, `ldr=-1`, `auto=0`, `auto_active=0`. Some older source comments say pins are pending; the **knowledge is no longer pending**, while **activation/integration remains pending**. The production manifest now separates pin-knowledge flags from activation-pending flags; that documentation correction did not change firmware or settings.

A possible future runtime configuration, after rechecking the 11 dB endpoints on the physical board, is:

```text
RGB 4 17 16 1
LDR 34 618 0
AUTOBRIGHT ON
DEVICE
```

Here `LDR` takes **dark then bright**, so high-to-low is inverse. This block is a proposed integration procedure; it was **not executed by this handoff** and is not the current setting. An old observed 618 is not a guarantee of the full useful lighting range. Preserve the user's manual duty and other preferences before testing.

Production automatic brightness samples every 100 ms, smooths with approximately `(old*7 + sample)/8`, changes duty when the difference is at least 2, and maps to duty 40..255 by default. It never intentionally turns the backlight fully off. Manual `BRIGHTNESS` disables automatic mode. The ON choice can persist with no configured pin, showing WAIT PIN and keeping manual brightness.

Changing static GPIO defaults alone will not override an already saved production settings blob. Use the runtime commands or a deliberate, field-scoped migration; do not erase all NVS to apply known pins. The touch profile hash should invalidate only calibration when the touch basis changes.

## 9. UI, scripts and persistence

### What is available on the panel

The editor has a compact QWERTY/symbol keyboard, a read/keyboard toggle, bounded undo/redo, selection/clipboard, indentation and templates. RUN preserves workspace; Clear & Run clears it. Plots support plot/stem, finite autoscaling, labels, grid/hold, subplot panels, cursors/deltas, zoom/pan/reset and panel enlargement. Console/workspace/matrix views and command history are available. Error positions navigate to the relevant source, with a read-only preview for another function file. Lab guides have bounded parameters, editable generated copies and read-only originals.

Startup is intentionally spelled **`matlap interpruter`** as requested. It is green, double the original title size, for **2 seconds**. A second **2-second** page shows exactly these four names, in this order:

1. **Abbas Fadhil** — عباس فاضل
2. **Ali Yasser** — علي ياسر
3. **Hisham Al-Fateh** — هشام الفاتح
4. **Hassan Safaa** — حسن صفاء

Zaid Samir was removed. The drawing code iterates the actual array and computes a four-name layout; do not restore the old hardcoded `i < 5` loop. The green title spelling, timing and size were not changed during the student-name update.

### Persistent versus volatile state

| State | Storage / behavior |
| --- | --- |
| Named `.m` scripts | LittleFS; explicit SAVE / PUT writes them |
| Editor recovery buffer | LittleFS `/autosave.m` |
| Recovery source filename | LittleFS `/last.txt` |
| Display/touch/RGB/brightness settings | NVS `minimat`, versioned/checksummed `device` blob; current schema version 3, 24 int32 words |
| Keyboard visibility, indentation, read-only state, guide parameters | Other keys in `minimat` |
| Diagnostic ADC saved ranges | Separate `cyd-debug` namespace |
| Diagnostic lifetime raw touch limits and swap | Separate `cyd-touch` namespace |
| Workspace variables, figures, undo/redo and command history | Bounded RAM; do not promise restoration after reboot |
| Trace-sketch ink and counters | Current boot/LCD memory; limits persist independently |

Editor recovery is normally debounced for **2.5 seconds**, and is flushed before RUN, CLEAR_RUN, console execution and TEST. A failed write leaves recovery pending for retry and warns; named files are not silently overwritten by RUN. Function-file previews preserve the actual caller editor during recovery. On boot, the recovery buffer is used if it exists, including an intentionally empty buffer; otherwise lab 3 is the initial editor source.

The interpreter provisions missing bundled lab/helper files from embedded sources on boot. It does not normally overwrite an existing file. However, if `LittleFS.begin(false)` fails, setup attempts `LittleFS.begin(true)`, which may format. Preserve the partition map and backups rather than assuming a mount failure is harmless.

### USB protocol essentials

Commands are uppercase, one line at 115200 baud. Names are validated and `.m` is generally added by file commands. `HELP` is the current firmware command reference.

```text
STATUS
DEVICE
BUFFER
LIST
LOAD name
SAVE name
RUN
CLEAR_RUN
STOP
EDITOR
```

For a replacement recovery/editor buffer, use `BEGIN`, source lines, then `.END`. For a named saved upload, use `PUT name`, source lines, then `.END`; `.ABORT` cancels an upload. `BUFFER` is preferable for exact recovery-buffer checks: its framing/trailing newline differs from `LOAD`, and board responses may contain CRLF. Save private backups under ignored `tmp/`, not public logs containing the user's script.

`tools/minimat.py` supports `upload` and `command`, not an invented download subcommand. Example:

```sh
.venv/bin/python tools/minimat.py --port /dev/ttyUSB0 command DEVICE
.venv/bin/python tools/minimat.py upload /path/to/a/new_script.m --name my_script.m --run
```

Uploading changes the editor and saves the named destination. For a backup session, capture current STATUS and BUFFER before loading other files, record each required named script, then restore the original buffer/name. The `Board` API can do this in one session, but opening it can reset the board. Save or let pending edits recover before connecting.

## 10. Build, flash and restore

### Toolchain

Pinned project platform: **espressif32@6.9.0**, Arduino framework package recorded as **3.20017.241212+sha.dcc1105b**, C++17 with exceptions. Existing host tools checked for this handoff: **PlatformIO Core 6.2.0**, **Python 3.12.16**, **GCC 14.2.0**, **pyserial 3.5**, **Pillow 13.0.0**. Platform/tool packages are pinned by the project; do not upgrade them as an incidental debugging step.

Reuse the existing `.venv` when present. On a fresh checkout, create a Python 3.12-compatible environment and install the CLI plus the listed host dependencies:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install platformio==6.2.0
.venv/bin/python -m pip install -r tools/requirements.txt
```

### Main firmware

Run from `/home/dodobird/Dev/cydmatlap`:

```sh
.venv/bin/pio run -e cyd
.venv/bin/pio run -e cyd -t upload --upload-port /dev/ttyUSB0
```

If lab sources changed, run `python3 tools/embed_labs.py` first and review the generated header. Do not regenerate examples with accidental personal edits. Main build output is `.pio/build/cyd/firmware.bin`.

### Diagnostic applications

```sh
.venv/bin/pio run -d debugging -e hardware-debug -t upload --upload-port /dev/ttyUSB0
.venv/bin/pio run -d debugging -e touch-debug -t upload --upload-port /dev/ttyUSB0
```

Use **one explicit environment** when uploading; do not accidentally upload both diagnostics sequentially. Source filters select `main.cpp` or `touch.cpp`. The debug project uses the parent's partition file, headers and support library; copy/clone the whole repository, not only that subfolder. Normal diagnostic uploads replace the application but preserve the matching LittleFS/NVS layout. They do not mount LittleFS and only read production display settings.

To return to the actual interpreter, use the root `cyd` upload again. The last deliberate return happened before the names and touch-settling updates; the board should remain on the main interpreter now.

### Flash layout

| Region | Offset | Size |
| --- | --- | --- |
| Bootloader | `0x1000` | Supplied by SDK image |
| Partition table | `0x8000` | Supplied by build |
| NVS | `0x9000` | `0x5000` (20 KiB) |
| OTA metadata / boot_app0 | `0xE000` | `0x2000` (8 KiB) |
| app0 | `0x10000` | `0x1E0000` |
| app1 | `0x1F0000` | `0x1E0000` |
| LittleFS (partition label `spiffs`) | `0x3D0000` | `0x30000` (192 KiB) |

Application-only image: flash at **`0x10000`** on a board with this matching bootloader/layout. Merged image: **`0x0`**. The full image contains filler across the NVS address range, so it replaces saved settings. Its current short length does not directly cover the LittleFS region; do not inaccurately describe it as necessarily erasing all filesystem bytes. Still back up scripts, and never change partition layouts or run filesystem upload/erase casually.

### Exporting matching binaries after a future firmware change

```sh
cp .pio/build/cyd/firmware.bin output/firmware/minimat-cyd-2.4-app.bin
.venv/bin/python /home/dodobird/.platformio/packages/tool-esptoolpy/esptool.py --chip esp32 merge_bin \
  -o output/firmware/minimat-cyd-2.4-full.bin \
  0x1000 .pio/build/cyd/bootloader.bin \
  0x8000 .pio/build/cyd/partitions.bin \
  0xe000 /home/dodobird/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin \
  0x10000 .pio/build/cyd/firmware.bin
```

SDK package paths above are the current local paths; locate equivalent packages on another machine. Verify exported app bytes match the build, update hashes/source fingerprints, and identify exactly which tests were rerun. Do not refresh timestamps on every historical test and imply all were executed against the new binary.

## 11. Testing procedures and tool effects

### Before any board test

1. Identify the intended firmware target and confirm the port. Close other monitors; **one process owns `/dev/ttyUSB0` at a time**.
2. Ask the person physically using the panel to avoid input during automation, or schedule a quiet moment. A tap on STOP can legitimately cancel TEST. A Dec 7 run stopped during lab 9 from a user touch; the rerun passed 10/10. Do not label that cancellation a heap crash.
3. Back up current editor buffer/name, user scripts, and DEVICE/UISTATE preferences appropriate to the test. The board may be actively edited; its buffer is not guaranteed to equal `data/lab03_plotting.m`.
4. Read the selected test's current source and preconditions. Many helpers reset the board on Serial open. The application can reboot before a command is sent.
5. Run tools from the repository root. Do not run two native builds writing `tmp/native/*.o` simultaneously either.
6. Use returned process/session handles to wait for a real running job. If a wait times out, inspect/re-poll that job rather than starting another copy or opening another Serial owner.

### A. Host-only suite

```sh
bash tools/test_native.sh
```

It compiles MiniMat/Symbolic objects once and runs core labs and `.m` corpora, robustness, device, workflow/numerics, recovery and interpreter-edge executables. Flags include AddressSanitizer, UndefinedBehaviorSanitizer and float-cast-overflow checks. Expected markers include:

```text
ALL TESTS PASSED
ROBUSTNESS PASSED
TOUCH SETTLING TESTS PASSED
DEVICE TESTS PASSED
UPGRADE TESTS PASSED
RECOVERY TESTS PASSED
INTERPRETER EDGE SCRIPT PASSED
INTERPRETER ROUND TWO SCRIPT PASSED
INTERPRETER REVIEW PASSED
```

Coverage includes 3,000 malformed scripts, 100 randomized complex-system residual checks, 100 randomized nested-index assignments, 125 independently checked power chains, FFT references, scaled solves, analytic step responses, all guide parameters at minimum/default/maximum, and caller-state failure injection. A full fresh host run was performed during handoff preparation; see [handoff-native.log](docs/verification/handoff-native.log). No MCU reset is needed.

For just changed device/timing logic:

```sh
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined \
  -Ilib/DeviceSupport -Ilib/UiSupport tests/device.cpp -o /tmp/cyd-device-test
/tmp/cyd-device-test
```

For the measured calibration/crosshairs:

```sh
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined \
  -Ilib/DeviceSupport -Idebugging/src debugging/test_accuracy.cpp -o /tmp/cyd-accuracy-test
/tmp/cyd-accuracy-test
```

Expected: `ACCURACY MAPPING PASSED` with **36 target round trips**, plus the swapped-corner assertions. Neither host test proves that a person placed a stylus at a particular pixel.

### B. Minimal production smoke check

After backing up and allowing any recovery write to finish, use a single Serial session:

```text
STATUS
DEVICE
assert(2+2==4);
TEST
EDITOR
```

Acceptance: filesystem ready, main `MINIMAT READY` banner, `count=4` splash boot line, expected calibration and rotations, `REPL OK`, `TEST SUMMARY 10/10`, no panic/stack-smashing/brownout, and original editor BUFFER unchanged. TEST runs **embedded ROM examples**, so it does not prove every user-modified LittleFS file matches repository sources. It clears interpreter workspace/figure as part of self-test and temporarily uses the result view; it restores the editor text. Leave EDITOR open afterwards.

`tools/minimat.py command TEST` can run the suite, but its next invocation opens another `Board` session and may reset the device again. A persistent Serial session is preferable when state must be retained.

### C. Hardware tool matrix

Run each with `.venv/bin/python PATH` after the matching firmware is flashed. Evidence under `docs/verification/` is historical unless a current run updates it.

| Tool | What it exercises | Side effects / preconditions |
| --- | --- | --- |
| `tools/verify_interpreter.py` | Both interpreter edge corpora, invalid-input recovery, closure factories/budgets, source locations, logical workspace screenshot | Unique temporary scripts; attempts to restore original editor and remove its own files; clears runtime workspace/figure; SCREEN pauses sampling during readback |
| `tools/verify_upgrades.py --no-capture` | Editor, keyboard, error preview, workspace/console, plots, all ten guides, numerical checks | Requires RC guide resistance 1000 and auto-indent enabled; unique fixtures/editor restoration; still forces an input screenshot even with `--no-capture` |
| `tools/verify_run_recovery.py` | RUN/CLEAR_RUN/console/TEST immediate reboot protection, idle autosave, oversized parameter-frame recovery | Five actual resets, unique temporary scripts, original buffer/keyboard restored; interrupts INPUT intentionally |
| `tools/verify_resource_edges.py` | Parser heap exhaustion, variable/symbol limits, execution checkpoint limit, invalid character writes and reuse | Unique fixtures and recovery restore; execution-limit section may take about a minute; expected errors are success conditions |
| `tools/verify_repeat_suites.py` | Three consecutive ROM suites with heap metrics | Loads lab 3 at the end and clears workspace/figure; does **not** preserve an arbitrary original editor |
| `tools/verify_board.py` | Broad Serial/file/UI/ROM/core acceptance | **Overwrites every named file from `data/`**, creates generic test files, changes editor and leaves lab 3 loaded; only use after backup/on a controlled board |
| `tools/verify_limits.py` | Nested blocks/recursion/workspace failures and reuse | Creates named fixtures and does not remove them itself; leaves lab 3 loaded |
| `tools/verify_ui_storage.py` | Legacy Save As/file-picker/storage actions | Expects fixtures from older runs (`touchcheck.m`), creates `ui.m`, changes editor; not standalone data-preserving acceptance |
| `tools/verify_device_review.py` | Settings/input/conversion/storage regressions | Legacy assumptions include old static calibration values; changes settings/files, ends at defaults/lab 3. Review/update assertions before using with this measured profile |
| `tools/verify_settings_persistence.py` | Real pre/post-upgrade settings and reboots | Two stages, deliberately changes rotation/theme/calibration/duty/auto; expects disabled LDR; final restoration explicitly sets LDR disabled/full inverse range. Review before using on an integrated LDR configuration |
| `tools/verify_lab_provisioning.py` | Removal/reboot restoration of missing bundled sources | First requires exact pristine source comparisons; removes bundled files; assumes there are no extra `.m` files; not for a board with personal or edited labs |
| `tools/final_check.py` | Exact file inventory/source comparison and all stored lab executions | Requires exactly repository `data/*.m` names/content, so fails legitimately for user files/edits; LOAD changes editor and it leaves lab 3 loaded |
| `tools/clean_device_test_files.py` | Remove recognized historical fixtures | Compares exact contents before removing, but LOAD operations change editor; generic fixture names may belong to the user now; inspect first |
| `tools/capture_review_screens.py` | Title/name/settings/editor/plots LCD images | Actively changes settings/views and loads lab 3; not a passive screenshot utility |
| `tools/capture_workflow_screens.py` | Workflow LCD captures | Read current source before using; changes views/state for screenshots |
| `tools/write_verification_report.py` | Regenerate report/manifest from existing logs and current images | Host-only, but assumes older acceptance artifacts and still hardcodes unknown-pin flags; can discard newer provenance fields/notes. Review/update it before regeneration; do not use it to turn historical results into a new full validation claim |
| `debugging/verify.py` | All eight LED latch patterns, ADC modes/ranges, buttons and saved-range reboot | Requires `hardware-debug`; restores prior saved range for initial mode, leaves LEDs OFF/stream OFF; diagnostic pin drives occur intentionally |
| `debugging/verify_touch.py` | Swapped/unswapped coordinate checks, clipping, synthetic DOT isolation, actual LCD pixel, clear/save/reboot | Requires `touch-debug`; temporarily changes swap and clears traces; retains physical raw extrema, ends swap ON after reboot |

No script's `finally` clause is a power-loss guarantee. Keep external backups and inspect partial-run state after a disconnected cable, timeout, exception or cancellation.

### D. Settings persistence procedure

The existing staged script is:

```sh
.venv/bin/python tools/verify_settings_persistence.py --prepare
# Perform the intended NORMAL application upload here.
.venv/bin/python tools/verify_settings_persistence.py
```

Preparation stores the original DEVICE snapshot in ignored `tmp/settings-before-persistence.json` and installs recognizable test settings. Post-upgrade assertions assume the prepared state and deliberately reboot. Do not run the second half alone or delete the snapshot halfway through. If the LDR has since been integrated, first adapt the script's disabled-LDR precondition and restoration logic. Review whether a changed static touch profile is expected to migrate calibration, rather than incorrectly asserting that old arbitrary endpoints survive that deliberate change.

### E. LDR/LED diagnostic acceptance

Flash `hardware-debug`, then use its three named channel buttons or `LED pin 0/1`. Verify the red/green/blue identification against the user-confirmed pins and all eight independent combinations. A low output latch is the electrical drive command; observe the LEDs to assess current/brightness. Red being dimmer is a separate observation.

With LEDs in a consistent state and fixed screen backlight, RESET MIN/MAX, choose an ADC attenuation, cover the sensor, then illuminate it. Record minimum, maximum, raw/mV, clipping flags and mode. SAVE only with a meaningful span (at least 32 counts). Repeat under representative room and dark conditions. Keep ranges per attenuation and recheck after reboot. ADC values need not span 0..4095 for this divider. Restore the desired production configuration and main firmware only after the experiment; do not leave automatic brightness unexpectedly active during a touch comparison.

### F. LCD capture and touch evidence limits

`SCREEN` emits P6 PPM: `P6\n320 240\n255\n`, followed by **230,400 RGB bytes**. At 115200 baud a full frame takes roughly 20 seconds plus overhead; firmware capture blocks normal sampling/UI work during the transfer. Do not interpret that temporary freeze as a settling regression. Disable streaming before capture or use the diagnostic SCREEN command, which does so itself. Restore the Serial timeout afterwards.

`TAP` routes a synthetic pixel into the production dispatcher. `RAWTOUCH` calls the raw mapping/calibration handler. Neither passes through the first-contact gate/electrical panel. A screenshot proves LCD memory content, not physical backlight, colour inversion, LED light output or stylus location. Recent real touch samples and user confirmations are valuable separate evidence, but no controlled physical accuracy limit is certified.

## 12. Interpreter fixes and remaining compatibility limits

Detailed reproductions: [interpreter-review.md](docs/interpreter-review.md). Numerical choices: [numerics.md](docs/numerics.md). Manual mapping: [lab-coverage.md](docs/lab-coverage.md).

### Completed fixes worth preserving

- Quoted strings such as `'clear'`, `'end'` and `'else'` remain data instead of invoking commands or terminating blocks. Quoted punctuation is ignored by structural scanners.
- Nested `end` inherits the correct enclosing index context; nested arrays override/restore it. Both reads and indexed writes were fixed. Colon assignment only recognizes an unquoted colon.
- Linear indexing follows column-major MATLAB order; when both arrays are vectors, result orientation follows the indexed vector. `A(:)` remains a column.
- Comparisons/logical operators retain logical type. Logical masks select true positions rather than repeatedly indexing element 1; bounds are checked and logical writes normalize values. NaN cannot silently mutate a logical array.
- Semicolon suppresses printing but still updates `ans`. Bare variable display/void calls preserve it. Empty numeric results and handles count as returned values; assigning a void call is rejected.
- Anonymous functions snapshot referenced variables, support `@()`, retain definition-source diagnostics and escaped string bodies, survive factory returns, and restore caller frames on failure. Shared capture environments are counted once; captured arrays count toward workspace limits; nesting/count are bounded.
- Named function headers validate names, separators, duplicate parameters/outputs and trailing tokens before binding. RAII frames restore variables and depth even when allocation/guard failures occur during parameter binding.
- Empty reductions and `std(A,w,dim)` were corrected: sample normalization `w=0`, population `w=1`; sum([])=0, empty mean/median/std=NaN. Complex sorting uses magnitude then phase, ascending NaNs last, extrema omit NaNs, median propagates them.
- Finite large colon/linspace ranges avoid float intermediate subtraction overflow; median midpoint uses wider intermediates. Malformed standalone `.` is rejected.
- `str2double` parses numeric literals rather than executing interpreter code. `str2num` remains expression-based by design.
- Powers and transposes share a precedence level and associate left-to-right: `2^3^2=64`, `2^(3^2)=512`, and `A^2'` transposes the power result. An older test expected 512 for the unparenthesized form and was corrected against the documented language rule.
- Short-circuit operands are parsed with the normal grammar while suppressing evaluation. This preserves matrix-entry boundaries, catches `true || +`, avoids executing skipped calls and respects depth/stack limits.
- Loop columns retain logical/character types. Unary signs on character arrays produce numeric code values rather than corrupting text metadata.
- Multi-output bookkeeping is cleared by composite expressions; `[a,b]=size(A)+1` cannot reuse stale outputs from `size`. Output-target lists validate before RHS execution. Single bracketed output targets work for ordinary single values.
- Conditional scanners reject duplicate else, elseif after else, direct loop branches and invalid else/end trailers.

### Resource and API boundaries

| Area | Current limit / behavior |
| --- | --- |
| Numeric storage | `complex<float>` arrays; use scale-appropriate tolerance, commonly around `1e-4`, not desktop-double `1e-10` |
| Array size | 2,048 cells |
| Workspace | 8,192 numeric cells, 96 names; includes retained capture arrays, not every byte of parser/metadata overhead |
| Capture graph | 96 distinct environments, depth 8; shared environments counted once |
| Script source | 16 KiB; token-heavy input can exhaust available parser memory sooner |
| Expression / block / call nesting | 12 / 8 / 4, with additional combined stack-headroom guard |
| Execution | 200,000 checkpoints; cooperative callbacks keep Stop/Serial serviced |
| Plot | 8,192 total points; eight curves per axes, four subplot cells; one current figure |
| Matrix division | Square nonsingular solve; scaled pivots reject unresolved systems at float precision |
| Matrix power | Square matrix with integer exponent -64..64 |
| FFT/IFFT | Power-of-two radix-2; other lengths direct DFT with wider accumulation; transform cap 2,048 |
| Filter | Vector, zero initial state; nonfinite output rejected |
| `tf` / `step` | Proper real continuous-time SISO, order at most eight; sampled RK4 step response; increasing time starting at zero |
| Symbolic | Degree 16, expanded terms 128; restricted algebra, solving/calculus/limits/series |
| Editor history | At most 20 states and 32 KiB per undo/redo stack; command history at most 16 entries |

No general cells/structs/objects, arbitrary N-dimensional arrays, full toolboxes/window manager, general automatic growth or modern implicit expansion beyond scalars. `switch/case` is unsupported; rewrite the relevant lab exercise with if/elseif/else. Anonymous bodies are single expressions; nested anonymous literals inside larger argument/array expressions are outside the supported grammar. Empty concatenation is limited. Call zero-argument named functions with `()`. Multi-output targets accept names, not indexed targets or `~` placeholders. Inactive control bodies are not fully compiled ahead of execution. Parenthesize chained powers containing signed exponents.

These are boundaries to state honestly, not evidence that all unsupported MATLAB behavior should be added without a new scope decision.

## 13. Next work and completion criteria

### Priority 1 — confirm the last requested physical fix

Run the manual main-interpreter touch procedure in section 7. Capture whether the first-touch ghost is gone. Keep the confirmed axis mapping intact. Acceptance is the user's observed stable first action plus one action per press, not only a green unit test. If it fails, collect timestamped early raw samples and pressure without dispatching the unstable coordinate; change one cause at a time.

### Priority 2 — integrate the already identified optional hardware

The original persistent-auto-brightness extension is implemented logically but still not activated on the actual main profile. Reconfirm suitable **11 dB** dark/bright endpoints, apply GPIO34 and RGB R4/G17/B16 active-low through validated settings, preserve user preferences, and test physical response/reboot. Decide with actual observations whether red intensity needs compensation. Document the resulting DEVICE output and ADC mode. This handoff does not silently enable any of it.

### Priority 3 — finish physical usability and release checks

Exercise small keyboard/menu hitboxes, edge taps, plot cursors, settings calibration, Save/Load and cancellation with actual touch. Preserve the user's scripts and editor. Run relevant native/device/feature tests for changes made; do not rerun destructive broad utilities without backup. Refresh exports and verification with accurate scope/dates. Keep the main interpreter flashed and editor ready at the end.

### Documentation maintenance

The handoff corrected stale README calibration, unknown-pin wording, old current-binary claims and the report footer hash. The report generator still contains older hardcoded metadata assumptions. Bring that generator into line with the provenance/known-pin-versus-activation distinctions before using it to regenerate the reports. Diagnostic source manifests intentionally retain historical build hashes; do not make them look current without rebuilding and recording scope.

### Ongoing interpreter work

Use new user scripts/manual requirements and failing independent examples to choose further bug hunts. Prefer regressions that expose real semantic errors, numerical failures or recovery problems. Do not replace the interpreter with Octave, promise full MATLAB compatibility, weaken independent tests to match wrong results, remove resource guards, or trade away required features merely for an easier green check.

## 14. Troubleshooting and working conventions

| Symptom | First checks |
| --- | --- |
| Touch is rotated/transposed | Read DEVICE; keep TFT rotation 3, touch rotation 1, swap 1 and post-swap bounds. Compare raw-controller axes with mapped coordinates |
| First tap wrong, later stable | Latest 50 ms gate is the targeted fix; verify physically. Keep SPI restore and fresh sample after the window |
| Touch reads nonsense after drawing | Inspect shared HSPI full-duplex restoration before XPT transfers, chip selects and correct S024R pin map |
| Very quick tap does nothing | Under-50 ms contacts are intentionally discarded; 120 ms accepted-press cooldown also remains |
| Held key only acts once | Current production behavior is one event per press, not auto-repeat |
| Screen white/purple or inverted | Check INVERT separately from THEME; LCD memory colours alone do not establish optical inversion |
| LDR zero but SDK mV nonzero | FLOOR condition / calibration offset; try covering sensor and correct attenuation, not fake expanded precision |
| LDR appears to have wrong brightness direction | Bright light should reduce counts for the supplied divider; set dark endpoint high and bright endpoint low, verify actual ADC mode |
| RGB command gives wrong colours | Command order is R,G,B = 4,17,16; diagnostic button order is 17,4,16 |
| Red seems absent with other channels | User corrected this to “on but weak”; compare brightness/current instead of inventing a channel-exclusion bug |
| TEST ends with “Stopped by user” | Check real touches/STOP, rather than treating an intentional cancellation as a parser crash |
| Serial helper cannot find boot marker | Confirm flashed target, single port owner, cable/permissions and reset behavior. Do not start concurrent monitors or blindly duplicate a live job |
| Literal guide NOT_FOUND logs at boot | Missing optional guide preference keys fall back to defaults; distinguish them from a panic |
| Missing core-dump partition SDK message | Current partition table has no core-dump region. Historical boots contain this diagnostic without a runtime panic |
| Source lines like `\r\n` appear unexpectedly | Account for protocol framing, CRLF and BUFFER/LOAD differences before asserting source equality |
| Old verifier asserts `200,3800,...` | That expectation predates the measured calibration; review/update the test rather than revert the confirmed mapping |
| Firmware updates did not enable new GPIO defaults | Saved NVS settings override first-boot defaults; use scoped migration/runtime commands |
| Recovery comes back with personal changes to lab 3 | Expected: autosave is separate from the named pristine lab source; do not replace it for test convenience |

Operational conventions from this work:

- The user dislikes repeated confirmation questions and expects authorized work to be carried through. Do reversible implementation/build/review work autonomously; do not ask again for permissions already given. Necessary physical feedback can still be requested clearly when no software evidence can establish it.
- Main is the requested public delivery branch. Make concrete commits, push authorized changes, and distinguish firmware commits from documentation-only commits.
- Do not publish passwords, credentials, local private program backups or reference PDFs. No credential is necessary to understand this handoff. The local schematic image remains untracked intentionally.
- `tmp/`, `.venv/`, `.pio/`, `__pycache__/`, the manual PDF and extracted manual text are ignored. Do not interpret an untracked local reference as disposable clutter.
- Avoid unsolicited SDK/driver updates. Use the known working panel driver and pins. Keep per-change tests proportional and meaningful.
- Preserve work when execution takes time: poll the specific job/session, inspect authoritative completion, and do not restart an upload because a tool wait merely timed out.
- Never have two Serial owners. Native compile and firmware build can run independently, but two host builds sharing the same temporary object names cannot.

## 15. Chronology and evidence index

### Milestones

| Commit | Work |
| --- | --- |
| `06f8b0b` | Editor/lab/plot workflow upgrades and numerical safeguards |
| `9e53413` | Protect pending editor recovery before execution; caller-frame restoration on binding failures |
| `826fc1d` | First interpreter edge review: indexing, logicals, captures, reductions, answer values, literal conversion |
| `e56f30a` | Second review: precedence, skipped operands, output binding, loop/character types, branch validation |
| `0768dea` | Separate LDR calibrator and active-low LED pin tester |
| `51cbdd6` | Swapped-axis touch trace sketch, lifetime raw limits; ADC mode choices and colour mapping |
| `2844893` | Corrected native touch bounds, nine-point accuracy crosshairs and tests |
| `c8fa561` | Return to actual interpreter, four English student names and measured calibration |
| `a76a716` | Current firmware: nonblocking 50 ms touch settling with fresh coordinates |

### Evidence to open first

| Evidence | What it establishes |
| --- | --- |
| [manifest.json](docs/verification/manifest.json) | Current main image hashes/source fingerprints, current versus earlier verification scope, last recorded settings |
| [touch-settle.log](docs/verification/touch-settle.log) | Latest firmware boot, count=4, active calibration, REPL, retained editor; does not prove physical stabilization |
| [device-tests.log](docs/verification/device-tests.log) | 50 ms boundary and device model tests under sanitizers |
| [interpreter-return.log](docs/verification/interpreter-return.log) | Four-name return, active measured mapping, 10/10 ROM labs and preserved editor |
| [splash-names.png](docs/verification/splash-names.png) | Four rendered English names from actual LCD memory |
| [interpreter-review.log](docs/verification/interpreter-review.log) | On-device semantic/error/closure/limit checks from both review rounds |
| [native.log](docs/verification/native.log) | Earlier complete native baseline; new handoff rerun is separately recorded |
| [handoff-native.log](docs/verification/handoff-native.log) | Current-source host-only suite rerun during handoff preparation |
| [run-recovery.log](docs/verification/run-recovery.log) | Five physical board resets protecting pending execution/idle edits and caller frames |
| [upgrades.log](docs/verification/upgrades.log) | Actual firmware event routing for upgraded UI and all ten guides |
| [resource-edges.log](docs/verification/resource-edges.log) | Real-board resource errors and subsequent reuse |
| [repeated-suites.log](docs/verification/repeated-suites.log) | Historical three 10/10 suites; minimum recorded free heap 237,840 bytes |
| [debug touch manifest](debugging/verification/touch-manifest.json) | Diagnostic image/source scope, corrected raw bounds and positive measured-range reboot result |
| [debug touch log](debugging/verification/touch-hardware.log) | Synthetic mapping checks separated from actual user touch samples; saved bounds retained |
| [debug LDR/LED log](debugging/verification/hardware.log) | Eight output-latch patterns, ADC modes, saved-range checks, observed raw readings |
| [handoff audit](docs/handoff-audit.json) | Checks performed for this handoff: source/image fingerprints, links, host checks and firmware baseline |

### Handoff completion boundary

The handoff supplies the current state, what was requested, what was implemented, calibration derivation, exact build/restore commands, reproducible testing and its side effects, evidence scope, known limits, and next actions. It does **not** represent a new firmware flash, confirmation of the still-unobserved physical settling fix, or activation of RGB/LDR in the production interpreter. Those remaining engineering tasks are deliberately visible rather than silently marked complete.
