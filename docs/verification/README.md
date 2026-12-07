# Hardware verification

For the current developer overview and exact test/activation status, read [HANDOFF.md](../../HANDOFF.md). Earlier acceptance evidence below remains dated to its original runs.

Touch update (2026-12-07): physical presses now wait 50 ms before reading a fresh coordinate. [Timing/device tests](device-tests.log) cover settling boundaries, release, held contacts, invalid samples and timer wrap; the [board check](touch-settle.log) confirms the interpreter is running with the current names/calibration and preserves the editor. Physical first-touch stability remains for the user to confirm.

Latest application update (2026-12-07): restored the interpreter with four student names and the confirmed swapped touch ranges (raw X 280–3850, Y 570–3770). The [return check](interpreter-return.log) verifies the four-name splash, active calibration, all ten built-in labs, and preservation of the current editor buffer. The exported binaries and source fingerprints are current; the broader regression evidence below is from the earlier review.

Verified 2026-11-29T17:54:32.703270+03:00 (Asia/Baghdad).

The firmware is flashed on the connected ESP32. The device was left in the editor with `lab03_plotting.m` loaded. Its LittleFS contains the ten lab scripts and the `two_resistors.m` helper; temporary verification scripts were removed.

| Requirement | Evidence |
| --- | --- |
| Lightweight C++ float/complex matrix interpreter; no Octave | `lib/MiniMat/`; Nov 29 recorded build: 29,896 bytes static RAM, 847,561 bytes program flash; latest build is recorded in `build-upload.log` |
| Required matrix operators, indexing, constructors and maths | [Native tests](native.log), [core tests](../../tests/core.cpp), [manual helpers](../../tests/manual_helpers.m), and on-device assertions in [board log](board.log) |
| `for`, `while`, `if/elseif/else/end`, nested execution | Core tests, labs 5–6, and [resource-limit recovery](limits.log) |
| `conv`, `fft`, `ifft`, `filter`, `tf`, `step` | Lab 10 assertions executed on-device; core tests also check feedback filtering and a first-order step response |
| Functions from the manual | Ten thematic lab scripts, text/bit helpers, named and anonymous functions, and bounded symbolic examples in experiments 8–9 |
| LittleFS, ten preinstalled labs, Serial LOAD/SAVE/RUN and uploads | Every stored lab was uploaded, read back, and run. [Boot provisioning](provisioning.log) restored all ten missing labs plus the helper with exact sources; the [final check after cleanup](final-check.log) reran all ten |
| Editor, keyboard, Save As, file picker, Clear, Back | Production tap-dispatch tests in [board log](board.log) and [UI/storage log](ui-storage.log); actual [editor LCD readback](editor.png) |
| Auto-scaled plots, labels, grid, hold, stem, subplots, console | Actual LCD readbacks: [measurement cursors](plot-cursors.png), [enlarged panel](plot-panel-enlarged.png), [workspace](workspace.png), [matrix inspector](matrix-inspector.png), [command prompt](command-console.png), [guide](guided-lab.png), [reading editor](editor-reading.png), [error position](error-location.png), [RC plot](plot.png), [subplots/stem](subplots.png), [console](console.png) |
| Compile and flash connected ESP32 | [Build/upload log](build-upload.log), including esptool flash hash verification |
| Ten labs without heap/stack crashes | Three consecutive firmware suites each passed 10/10. Lowest free heap recorded in those suites: **237,840 bytes**. [Repeated-suite log](repeated-suites.log) records the earlier review binary; [board log](board.log) records broader interaction/recovery checks |
| Cleanup and persistence | [Cleanup record](filesystem-cleanup.json) and [final reboot/readback/execution check](final-check.log) |

The new [workflow acceptance log](upgrades.log) exercises bounded editor undo/redo, selection and clipboard, keyboard visibility, indentation/templates, source-error navigation (including a separate function file), workspace and matrix views, on-device command history, plot cursors/zoom/pan/panels, guided parameter entry, and all ten guided experiments on the ESP32. [Numerical tests](../../tests/upgrades.cpp) compare reference FFTs, scaled solves and analytic responses; the [precision benchmark](precision-benchmark.log) informed retaining float storage with selected double intermediates. [Manual coverage audit](../lab-coverage.md) distinguishes the guides from original manual tasks.

The [interpreter edge-case review](../interpreter-review.md) and [current hardware acceptance log](interpreter-review.log) cover lexical captures, logical indexing, nested `end`, answer values, empty reductions, statistical normalization, literal conversion, left-associated powers/transposes, skipped-operand syntax and depth recovery, character-code signs, loop types, multi-output provenance, block structure, and memory/error recovery. The [logical workspace screenshot](logical-workspace.png) comes from the actual LCD.

Native tests passed with AddressSanitizer, UndefinedBehaviorSanitizer and float-cast-overflow checks, including 100 randomized complex linear-system residual checks and 3,000 malformed scripts. Hardware tests also verified input, cancellation, oversized arrays, execution limits, deep nesting, recursion, and workspace exhaustion, followed by successful interpreter reuse.

The keyboard/menu tests injected coordinates into the same handler called by XPT2046. The actual touch controller responded over the shared SPI bus and reported idle pressure zero. **Physical stylus presses were not performed remotely.** Four-point calibration is available under MENU if taps need adjustment. LCD screenshots were read from the display's memory, rather than rendered by a host mock.

Execution recovery: [five real reboot checks](run-recovery.log) verify pending edits before RUN, CLEAR_RUN, console execution and TEST, plus idle source/filename autosave. Named script files remain unchanged until SAVE. The same device test rejects an oversized parameter workspace and then reuses the caller variables and ordinary functions. [Native fault-injection tests](../../tests/recovery.cpp) additionally throw during named and anonymous parameter binding to verify restoration of caller state and call depth.

A [resource stress run](resource-edges.log) verifies recovery after a 16 KB token-heavy script exhausts available parser memory, workspace overflow via assignments and symbols, the execution checkpoint limit, and rejected invalid character-array writes. The interpreter is reused successfully after each failure.

Device settings and edge-case review: [hardware review](device-review.log), [device menu/input checks](device-final.log), [conversion guards](conversion-edges.log), and [extreme plotting checks](plot-edges.log). Static calibration, sampling rotation, display flip, colour defaults and optional GPIOs are in [DeviceConfig.h](../../include/DeviceConfig.h). Settings are versioned/checksummed in NVS. [Upgrade and reboot tests](persistence.log) verified preservation of display preferences across the firmware upgrade and repeated hardware resets, including pending automatic brightness and its direction. [Device unit tests](device-tests.log) check inverse brightness mapping across the full ADC range.

Startup shows the green, doubled-size [title](splash-title.png) for two seconds, then the [four names](splash-names.png) for two seconds. The same production drawing routines were previewed for these memory readbacks; Serial timestamps verify the timed boot transitions. [Display settings](device-settings.png), a [light editor](editor-light.png), and the [unassigned step-response plot](step.png) were also captured. Inversion defaults ON for the reported panel. LCD-memory screenshots cannot measure optical inversion; the physical setting can be toggled from the menu.

RGB status logic and optional LDR mapping are implemented and tested. The wiring is now known (red=4, green=17, blue=16, active LOW; LDR=34), but **the production defaults and last recorded settings still disable these optional GPIOs**. Integration and physical brightness checks remain pending; see the handoff. The following generic default mapping is not the measured range of the actual divider. Auto brightness can be saved before the pin is assigned: [WAIT PIN screen](autobrightness-pending.png). It retains manual brightness until an input is configured. The default inverse range maps nominal 0 V to maximum brightness and 3.3 V to minimum; the adjacent button switches direction.

This is the documented MATLAB R2011-style educational subset, with single-precision numeric arrays and bounded symbolic/control functionality. See the [project guide](../../README.md) for supported syntax and limits. `step` returns response samples when assigned and draws a response when called without an assignment; full MATLAB toolbox/window-manager behavior is outside this mini-interpreter.

The SDK's boot message about a missing core-dump partition is a configuration diagnostic; the lab suites did not produce a panic, stack-smashing report, or crash reset.

Application SHA-256: `3b32c0149c42847221d6d2533f6a6cd65e54399544315a66109645d9e25ca840`. Binary sizes and source fingerprints are in [manifest.json](manifest.json). The exported application image matches the PlatformIO build byte for byte; the merged image includes its bootloader and partition table.
